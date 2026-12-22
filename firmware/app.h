// app.h - Everything that isn't time-critical: commands, logging, display, LED.
// Used by both main.c (bare metal) and main_freertos.c.

#ifndef APP_H
#define APP_H

void app_init(void);            // set up all hardware (call once)
void app_poll_commands(void);   // handle a typed command, if there is one
void app_print_samples(void);   // send waiting log samples to USB / UART / SD
void app_update_display(void);  // redraw a bit of the OLED, if it's time
void app_blink_led(void);

#endif // APP_H
