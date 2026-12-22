// sd_card.h - Reads and writes 512-byte blocks on a microSD card over SPI1.
// GP10 = SCK, GP11 = MOSI, GP12 = MISO, GP13 = CS.

#ifndef SD_CARD_H
#define SD_CARD_H

#include <stdbool.h>
#include <stdint.h>

#define SD_BLOCK_SIZE 512

bool sd_card_init(void);
bool sd_card_read(uint32_t block, uint8_t *data);
bool sd_card_write(uint32_t block, const uint8_t *data);

#endif // SD_CARD_H
