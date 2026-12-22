// sd_card.c - SD card in SPI mode, from the SD Physical Layer Simplified
// Specification, chapter 7. See sd_card.h.
//
// Every command is 6 bytes: 0x40 + number, a 4-byte argument, a checksum. The
// card then sends a reply byte. 0x00 = ready, 0x01 = idle (still starting up).

#include "sd_card.h"

#include "pico/stdlib.h"
#include "hardware/spi.h"

#define SD_SPI       spi1
#define SD_PIN_SCK   10
#define SD_PIN_MOSI  11
#define SD_PIN_MISO  12
#define SD_PIN_CS    13

#define SLOW_HZ      400000      // the spec's limit during start-up
#define FAST_HZ      12500000

#define R1_READY     0x00
#define R1_IDLE      0x01
#define DATA_TOKEN   0xFE        // marks the start of a data block

#define START_TIMEOUT_US  1000000
#define READ_TIMEOUT_US    200000
#define WRITE_TIMEOUT_US   500000

static bool s_block_addresses = false;   // true: SDHC/SDXC, false: older cards

// SPI always swaps a byte: to read one, we send 0xFF.
static uint8_t swap(uint8_t out) {
    uint8_t in;
    spi_write_read_blocking(SD_SPI, &out, &in, 1);
    return in;
}

// Finish talking to the card.
static void deselect(void) {
    gpio_put(SD_PIN_CS, 1);
    swap(0xFF);                  // the card needs 8 more clocks to let go of MISO
}

// Keep reading until the card sends a certain byte, or time runs out.
static bool wait_for(uint8_t wanted, uint32_t timeout_us) {
    uint32_t start = time_us_32();
    do {
        if (swap(0xFF) == wanted) return true;
    } while (time_us_32() - start < timeout_us);
    return false;
}

// Sends a command and returns the reply, or 0xFF if there wasn't one.
// Leaves the card selected, because some replies continue.
static uint8_t command(uint8_t number, uint32_t argument) {
    // Checksums are off in SPI mode, except for these two commands.
    uint8_t checksum = (number == 0) ? 0x95 : (number == 8) ? 0x87 : 0x01;
    const uint8_t frame[6] = {
        (uint8_t)(0x40 | number),
        (uint8_t)(argument >> 24), (uint8_t)(argument >> 16),
        (uint8_t)(argument >> 8),  (uint8_t)argument,
        checksum,
    };
    gpio_put(SD_PIN_CS, 1);
    swap(0xFF);
    gpio_put(SD_PIN_CS, 0);
    swap(0xFF);
    spi_write_blocking(SD_SPI, frame, sizeof frame);

    for (int i = 0; i < 10; i++) {
        uint8_t reply = swap(0xFF);
        if ((reply & 0x80) == 0) return reply;
    }
    return 0xFF;
}

// The start-up conversation from the spec: reset, identify, wait until ready.
static bool start_card(void) {
    // CMD0: reset, and switch the card to SPI mode.
    int tries = 0;
    while (command(0, 0) != R1_IDLE) {
        if (++tries >= 10) return false;
    }

    // CMD8: is this a version 2 card that works at 3.3 V?
    bool version2 = false;
    if (command(8, 0x1AA) == R1_IDLE) {
        uint8_t reply[4];
        for (int i = 0; i < 4; i++) reply[i] = swap(0xFF);
        if ((reply[2] & 0x0F) != 0x01 || reply[3] != 0xAA) return false;
        version2 = true;
    }

    // ACMD41: start up, and repeat until the card is ready.
    uint32_t start = time_us_32();
    while (true) {
        command(55, 0);          // "the next command is an application command"
        if (command(41, version2 ? 0x40000000u : 0) == R1_READY) break;
        if (time_us_32() - start > START_TIMEOUT_US) return false;
    }

    // CMD58: does it count in blocks (newer cards) or bytes (older cards)?
    s_block_addresses = false;
    if (version2) {
        if (command(58, 0) != R1_READY) return false;
        s_block_addresses = (swap(0xFF) & 0x40) != 0;
        for (int i = 0; i < 3; i++) swap(0xFF);
    }

    return s_block_addresses || command(16, SD_BLOCK_SIZE) == R1_READY;
}

// Set up the pins, then start the card slowly before speeding up.
bool sd_card_init(void) {
    spi_init(SD_SPI, SLOW_HZ);
    gpio_set_function(SD_PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SD_PIN_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SD_PIN_MISO, GPIO_FUNC_SPI);
    gpio_pull_up(SD_PIN_MISO);
    gpio_init(SD_PIN_CS);
    gpio_put(SD_PIN_CS, 1);
    gpio_set_dir(SD_PIN_CS, GPIO_OUT);

    sleep_ms(1);
    for (int i = 0; i < 10; i++) swap(0xFF);   // at least 74 clocks to wake it up

    bool ok = start_card();
    deselect();
    if (ok) spi_set_baudrate(SD_SPI, FAST_HZ);
    return ok;
}

// Newer cards want a block number, older ones a byte position.
static uint32_t address_of(uint32_t block) {
    return s_block_addresses ? block : block * SD_BLOCK_SIZE;
}

// CMD17: read one 512-byte block.
bool sd_card_read(uint32_t block, uint8_t *data) {
    bool ok = command(17, address_of(block)) == R1_READY
           && wait_for(DATA_TOKEN, READ_TIMEOUT_US);
    if (ok) {
        spi_read_blocking(SD_SPI, 0xFF, data, SD_BLOCK_SIZE);
        swap(0xFF);              // 2 checksum bytes, not used
        swap(0xFF);
    }
    deselect();
    return ok;
}

// CMD24: write one 512-byte block, then wait until the card has saved it.
bool sd_card_write(uint32_t block, const uint8_t *data) {
    bool ok = command(24, address_of(block)) == R1_READY;
    if (ok) {
        swap(0xFF);
        swap(DATA_TOKEN);
        spi_write_blocking(SD_SPI, data, SD_BLOCK_SIZE);
        swap(0xFF);              // 2 checksum bytes, not used
        swap(0xFF);
        ok = (swap(0xFF) & 0x1F) == 0x05            // "data accepted"
          && wait_for(0xFF, WRITE_TIMEOUT_US);      // sends 0x00 while busy
    }
    deselect();
    return ok;
}
