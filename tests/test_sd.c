// test_sd.c - The SD driver and log writer against a fake card.
#include <stdlib.h>
#include <string.h>
#include "check.h"
#include "sd_card.h"
#include "sd_log.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"

uint32_t stub_pins, stub_time_us;
int stub_pwm_level, stub_pwm_wrap;
gpio_irq_callback_t stub_gpio_callback;
const char *stub_typed;

// ---- The fake card: answers SPI bytes like a real SDHC card ----------------

#define CS_PIN 13
#define BLOCKS 400
static uint8_t g_disk[BLOCKS][512];
static bool    g_card_present = true;
static uint8_t g_out[600];           // bytes waiting to be sent back
static int     g_out_n = 0, g_out_i = 0;

static void reply(const uint8_t *bytes, int n) { memcpy(&g_out[g_out_n], bytes, n); g_out_n += n; }
static void reply1(uint8_t b) { reply(&b, 1); }

uint8_t stub_spi_swap(uint8_t in) {
    static uint8_t frame[6];
    static int frame_n = 0, data_n = -1, acmd_tries = 0;
    static bool app = false;
    static uint32_t write_block;

    if (!g_card_present) return 0xFF;
    if (gpio_get(CS_PIN)) { frame_n = 0; data_n = -1; g_out_n = g_out_i = 0; return 0xFF; }

    uint8_t out = (g_out_i < g_out_n) ? g_out[g_out_i++] : 0xFF;

    if (data_n >= 0) {                                      // receiving a data block
        if (data_n == 0) { if (in == 0xFE) data_n = 1; return out; }
        if (data_n <= 512) g_disk[write_block][data_n - 1] = in;
        if (++data_n == 515) { data_n = -1; const uint8_t r[] = { 0xE5, 0x00, 0x00, 0xFF }; reply(r, 4); }
        return out;
    }
    if (frame_n == 0 && (in & 0xC0) != 0x40) return out;
    frame[frame_n++] = in;
    if (frame_n < 6) return out;

    frame_n = 0; g_out_n = g_out_i = 0;
    uint32_t arg = (uint32_t)frame[1] << 24 | frame[2] << 16 | frame[3] << 8 | frame[4];
    int number = frame[0] & 0x3F;
    bool was_app = app; app = false;
    reply1(0xFF);                                           // a short delay, like a real card
    if (number == 0)       { CHECK(frame[5] == 0x95); reply1(0x01); }
    else if (number == 8)  { CHECK(frame[5] == 0x87); const uint8_t r[] = { 1, 0, 0, 1, 0xAA }; reply(r, 5); }
    else if (number == 55) { app = true; reply1(0x01); }
    else if (number == 41 && was_app) reply1(++acmd_tries >= 3 ? 0x00 : 0x01);
    else if (number == 58) { const uint8_t r[] = { 0, 0xC0, 0xFF, 0x80, 0 }; reply(r, 5); }
    else if (number == 17 && arg < BLOCKS) {
        reply1(0x00); reply1(0xFF); reply1(0xFE); reply(g_disk[arg], 512); reply1(0); reply1(0);
    }
    else if (number == 24 && arg < BLOCKS) { write_block = arg; data_n = 0; reply1(0x00); }
    else reply1(0x04);
    return out;
}

// ---- A tiny FAT32 disk -----------------------------------------------------

static void put16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }

enum { PART = 8, RESERVED = 4, FAT_BLOCKS = 2, PER_CLUSTER = 2,
       DATA = PART + RESERVED + 2 * FAT_BLOCKS, FIRST = 5, CLUSTERS = 6,
       FILE_START = DATA + (FIRST - 2) * PER_CLUSTER, FILE_BLOCKS = CLUSTERS * PER_CLUSTER };

static void make_disk(void) {
    memset(g_disk, 0, sizeof g_disk);
    put32(&g_disk[0][446 + 8], PART);
    put16(&g_disk[0][510], 0xAA55);

    uint8_t *boot = g_disk[PART];
    boot[0] = 0xEB; put16(&boot[11], 512); boot[13] = PER_CLUSTER; put16(&boot[14], RESERVED);
    boot[16] = 2; put32(&boot[36], FAT_BLOCKS); put32(&boot[44], 2); put16(&boot[510], 0xAA55);

    uint8_t *fat = g_disk[PART + RESERVED];
    put32(&fat[2 * 4], 3);                                  // the root folder uses 2 clusters
    put32(&fat[3 * 4], 0x0FFFFFFF);
    for (int i = 0; i < CLUSTERS; i++)
        put32(&fat[(FIRST + i) * 4], i + 1 < CLUSTERS ? (uint32_t)(FIRST + i + 1) : 0x0FFFFFFF);

    for (int b = 0; b < PER_CLUSTER; b++)                   // fill cluster 2 with other files
        for (int i = 0; i < 512; i += 32) { memcpy(&g_disk[DATA + b][i], "OTHER   TXT", 11); g_disk[DATA + b][i + 11] = 0x20; }
    uint8_t *entry = &g_disk[DATA + PER_CLUSTER][32];       // LOG.CSV is in cluster 3
    memcpy(entry - 32, "LOG     CSV", 11); entry[-32 + 11] = 0x10;   // a folder with the same name
    memcpy(entry, "LOG     CSV", 11); entry[11] = 0x20;
    put16(&entry[26], FIRST); put32(&entry[28], FILE_BLOCKS * 512);
}

static bool outside_file_unchanged(void) {
    static uint8_t now[BLOCKS][512];
    memcpy(now, g_disk, sizeof now);
    make_disk();
    bool same = memcmp(now, g_disk, FILE_START * 512) == 0
        && memcmp(now[FILE_START + FILE_BLOCKS], g_disk[FILE_START + FILE_BLOCKS],
                  (BLOCKS - FILE_START - FILE_BLOCKS) * 512) == 0;
    memcpy(g_disk, now, sizeof now);
    return same;
}

int main(void) {
    make_disk();
    CHECK(sd_log_open() == NULL);

    static char expected[4000];
    char line[32];
    for (int i = 0; i < 100; i++) {
        snprintf(line, sizeof line, "%d,120.0,119.5,0.4\n", i);
        strcat(expected, line);
        sd_log_write(line);
    }
    sd_log_close();
    strcat(expected, "\n# end\n");
    CHECK(memcmp(g_disk[FILE_START], expected, strlen(expected)) == 0);
    CHECK(outside_file_unchanged());

    CHECK(sd_log_open() == NULL);                           // far too much text
    for (int i = 0; i < 1000; i++) sd_log_write("0123456789\n");
    sd_log_close();
    CHECK(outside_file_unchanged());                        // never past the file
    CHECK(memcmp(g_disk[FILE_START + FILE_BLOCKS - 1], "\n# end\n", 7) == 0);

    make_disk();
    put32(&g_disk[PART + RESERVED][(FIRST + 1) * 4], 20);   // file in pieces
    CHECK(sd_log_open() != NULL);

    make_disk();
    g_disk[DATA + PER_CLUSTER][32] = 'X';                   // no LOG.CSV
    CHECK(sd_log_open() != NULL);

    make_disk();
    put32(&g_disk[PART][36], 0);                            // not FAT32
    CHECK(sd_log_open() != NULL);

    g_card_present = false;
    CHECK(sd_log_open() != NULL);
    sd_log_write("ignored\n");                              // must not crash
    return CHECK_REPORT();
}
