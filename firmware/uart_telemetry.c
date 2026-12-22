// uart_telemetry.c - 115200 baud, 8 data bits, no parity, 1 stop bit.
// Each byte takes 10 bits on the wire (start + 8 + stop), about 87 us.

#include "uart_telemetry.h"

#include "pico/stdlib.h"
#include "hardware/uart.h"

#define TELEMETRY_UART    uart0
#define TELEMETRY_BAUD    115200
#define TELEMETRY_PIN_TX  0
#define TELEMETRY_PIN_RX  1

// Set the speed and hand both pins to the UART hardware.
void uart_telemetry_init(void) {
    uart_init(TELEMETRY_UART, TELEMETRY_BAUD);
    gpio_set_function(TELEMETRY_PIN_TX, GPIO_FUNC_UART);
    gpio_set_function(TELEMETRY_PIN_RX, GPIO_FUNC_UART);
}

// Waits until the text has been handed over, so only call it from slow code.
void uart_telemetry_send(const char *text) {
    uart_puts(TELEMETRY_UART, text);
}
