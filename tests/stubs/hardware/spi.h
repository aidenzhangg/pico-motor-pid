#ifndef STUB_SPI_H
#define STUB_SPI_H
#include "pico/stdlib.h"
#define spi1 0
uint8_t stub_spi_swap(uint8_t out);   // the fake card, in test_sd.c
static inline void spi_init(int spi, uint hz) { (void)spi; (void)hz; }
static inline void spi_set_baudrate(int spi, uint hz) { (void)spi; (void)hz; }
static inline void spi_write_read_blocking(int spi, const uint8_t *out, uint8_t *in, size_t n) {
    (void)spi; for (size_t i = 0; i < n; i++) in[i] = stub_spi_swap(out[i]);
}
static inline void spi_write_blocking(int spi, const uint8_t *out, size_t n) {
    (void)spi; for (size_t i = 0; i < n; i++) stub_spi_swap(out[i]);
}
static inline void spi_read_blocking(int spi, uint8_t out, uint8_t *in, size_t n) {
    (void)spi; for (size_t i = 0; i < n; i++) in[i] = stub_spi_swap(out);
}
#endif
