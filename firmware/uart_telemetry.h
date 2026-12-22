// uart_telemetry.h - Copies the CSV log to UART0 (GP0 = TX, GP1 = RX).

#ifndef UART_TELEMETRY_H
#define UART_TELEMETRY_H

void uart_telemetry_init(void);
void uart_telemetry_send(const char *text);

#endif // UART_TELEMETRY_H
