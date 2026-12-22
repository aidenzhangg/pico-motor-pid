// sd_log.c - Finds LOG.CSV on a FAT32 card and writes text into it. See sd_log.h.
//
// How FAT32 is laid out, in order:
//   boot sector      sizes and positions of everything below
//   FAT              for each cluster (group of blocks): which cluster is next
//   data             the files and folders themselves
// The root folder is a list of 32-byte entries: name, first cluster, size.

#include "sd_log.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "sd_card.h"

#define FAT_END      0x0FFFFFF8u   // this or higher = last cluster of a file
#define FILE_NAME    "LOG     CSV" // how FAT stores "LOG.CSV"
#define END_MARKER   "\n# end\n"

static uint8_t  s_block[SD_BLOCK_SIZE];
static uint32_t s_fat_start, s_data_start, s_blocks_per_cluster;

static bool     s_open = false;
static uint32_t s_next_block, s_end_block;
static uint32_t s_used = 0;        // bytes waiting in s_block

// Numbers on the card are stored lowest byte first.
static uint32_t get16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return get16(p) | get16(p + 2) << 16; }

// Clusters are numbered from 2.
static uint32_t cluster_to_block(uint32_t cluster) {
    return s_data_start + (cluster - 2) * s_blocks_per_cluster;
}

// Look up the cluster after this one. Uses s_block, and remembers which part of
// the table is loaded to save reads.
static bool next_cluster(uint32_t cluster, uint32_t *loaded, uint32_t *next) {
    uint32_t block = s_fat_start + cluster / 128;   // 128 entries of 4 bytes per block
    if (block != *loaded) {
        if (!sd_card_read(block, s_block)) return false;
        *loaded = block;
    }
    *next = get32(&s_block[(cluster % 128) * 4]) & 0x0FFFFFFFu;
    return true;
}

// Does this block look like the start of a FAT volume?
static bool is_boot_sector(const uint8_t *b) {
    return (b[0] == 0xEB || b[0] == 0xE9) && get16(&b[11]) == SD_BLOCK_SIZE && b[13] != 0;
}

// Start the card and find LOG.CSV. Returns NULL, or what went wrong.
const char *sd_log_open(void) {
    s_open = false;
    if (!sd_card_init()) return "no card found";

    // 1. Find the boot sector: block 0, or where the partition table points.
    if (!sd_card_read(0, s_block)) return "read failed";
    if (get16(&s_block[510]) != 0xAA55) return "card not formatted";
    uint32_t start = 0;
    if (!is_boot_sector(s_block)) {
        start = get32(&s_block[446 + 8]);
        if (!sd_card_read(start, s_block)) return "read failed";
    }
    if (!is_boot_sector(s_block) || get16(&s_block[22]) != 0 || get32(&s_block[36]) == 0) {
        return "card must be FAT32";
    }

    s_blocks_per_cluster = s_block[13];
    s_fat_start = start + get16(&s_block[14]);
    s_data_start = s_fat_start + s_block[16] * get32(&s_block[36]);
    uint32_t folder = get32(&s_block[44]);

    // 2. Look for LOG.CSV in the root folder.
    uint32_t first = 0, size = 0;
    for (int guard = 0; first == 0; guard++) {
        if (folder < 2 || folder >= FAT_END || guard > 1000) return "LOG.CSV not found";
        for (uint32_t b = 0; b < s_blocks_per_cluster && first == 0; b++) {
            if (!sd_card_read(cluster_to_block(folder) + b, s_block)) return "read failed";
            for (int i = 0; i < SD_BLOCK_SIZE; i += 32) {
                const uint8_t *entry = &s_block[i];
                if (entry[0] == 0x00) return "LOG.CSV not found";   // end of the list
                bool is_file = (entry[11] & 0x18) == 0;             // not a label or folder
                if (is_file && memcmp(entry, FILE_NAME, 11) == 0) {
                    first = get16(&entry[20]) << 16 | get16(&entry[26]);
                    size = get32(&entry[28]);
                    if (first < 2) return "LOG.CSV is empty";
                    break;
                }
            }
        }
        uint32_t loaded = 0;
        if (first == 0 && !next_cluster(folder, &loaded, &folder)) return "read failed";
    }

    // 3. Check the file is in one piece, so we can write straight through it.
    uint32_t cluster_size = s_blocks_per_cluster * SD_BLOCK_SIZE;
    uint32_t clusters = size / cluster_size;
    if (clusters == 0) return "LOG.CSV is too small";
    uint32_t loaded = 0;
    for (uint32_t i = 0; i + 1 < clusters; i++) {
        uint32_t next;
        if (!next_cluster(first + i, &loaded, &next)) return "read failed";
        if (next != first + i + 1) return "LOG.CSV is in pieces: format the card, prepare again";
    }

    s_next_block = cluster_to_block(first);
    s_end_block = s_next_block + clusters * s_blocks_per_cluster;
    s_used = 0;
    s_open = true;
    return NULL;
}

// Collect text until there's a full block, then write it. Stops at limit.
static void write_bytes(const char *text, uint32_t limit) {
    for (; s_open && *text != '\0'; text++) {
        if (s_next_block >= limit) return;            // file full
        s_block[s_used++] = (uint8_t)*text;
        if (s_used == SD_BLOCK_SIZE) {
            s_used = 0;
            s_open = sd_card_write(s_next_block++, s_block);
        }
    }
}

// Add text to the file.
void sd_log_write(const char *text) {
    if (!s_open) return;
    write_bytes(text, s_end_block - 1);               // keep one block for the marker
}

// Add the end marker and write the last, partly filled block.
void sd_log_close(void) {
    if (!s_open) return;
    write_bytes(END_MARKER, s_end_block);
    while (s_open && s_used != 0) write_bytes("\n", s_end_block);   // fill the last block
    s_open = false;
}
