// app.c - Commands, logging, display and LED. See app.h.

#include "app.h"

#include <stdio.h>
#include "pico/stdlib.h"

#include "control.h"
#include "encoder.h"
#include "serial_cmd.h"
#include "uart_telemetry.h"
#include "oled.h"
#include "sd_log.h"

typedef enum { LOG_OFF, LOG_ON, LOG_RAW } log_mode_t;

static log_mode_t s_log = LOG_OFF;
static uint32_t   s_log_start_us = 0;

static const char *const MODE_NAMES[] = { "OFF", "DUTY", "SPEED", "POSITION" };

// Turn everything on, in a safe order: the motor starts off.
void app_init(void) {
    stdio_init_all();

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    control_init();
    serial_cmd_init();
#if ENABLE_UART
    uart_telemetry_init();
#endif
#if ENABLE_OLED
    oled_init();
#endif
}

// ---- Logging ---------------------------------------------------------------

// Every log line goes to USB, plus the UART and SD card if they're built in.
static void log_text(const char *text) {
    fputs(text, stdout);
#if ENABLE_SD
    sd_log_write(text);
#endif
}

// Print the column names, then let the control loop start saving samples.
static void start_log(log_mode_t mode) {
#if ENABLE_SD
    const char *error = sd_log_open();
    printf(error ? "# sd: %s\n" : "# sd: logging to LOG.CSV\n", error);
#endif
    const char *header = (mode == LOG_RAW) ? "time_us,count\n"
                                           : "time_ms,setpoint,measured,output\n";
    log_text(header);
#if ENABLE_UART
    uart_telemetry_send(header);
#endif
    s_log_start_us = time_us_32();
    s_log = mode;
    control_log_start();
}

// Stop, and say whether anything was lost.
static void stop_log(void) {
    control_log_stop();
    s_log = LOG_OFF;
#if ENABLE_SD
    sd_log_close();
#endif
    printf("# log off, %lu samples dropped, %lu encoder errors\n",
           (unsigned long)control_log_dropped(),
           (unsigned long)encoder_get_error_count());
}

// Turn waiting samples into text lines.
void app_print_samples(void) {
    if (s_log == LOG_OFF) return;

    control_sample_t s;
    char line[64];
    // At most 20 per call, so a "stop" is never stuck behind a long backlog.
    for (int n = 0; n < 20 && control_log_take(&s); n++) {
        uint32_t t = s.time_us - s_log_start_us;   // time since "log on"
        if (s_log == LOG_RAW) {
            snprintf(line, sizeof line, "%lu,%ld\n", (unsigned long)t, (long)s.count);
        } else {
            snprintf(line, sizeof line, "%.1f,%.1f,%.2f,%.4f\n", (double)t / 1000.0,
                     (double)s.setpoint, (double)s.measured, (double)s.output);
        }
        log_text(line);
#if ENABLE_UART
        // 115200 baud can't carry all 1000 lines a second, so send every 10th.
        static int skip = 0;
        if (++skip >= 10) { skip = 0; uart_telemetry_send(line); }
#endif
    }
}

// ---- Commands --------------------------------------------------------------

// Tell the laptop whether a command worked, and why not.
static void report(control_result_t result, const char *what, float value) {
    switch (result) {
    case CONTROL_OK:           printf("# %s %.3f\n", what, (double)value); break;
    case CONTROL_BAD_VALUE:    printf("# %s: value out of range\n", what); break;
    case CONTROL_MUST_STOP:    printf("# %s: send stop first\n", what); break;
    case CONTROL_NOT_MEASURED: printf("# %s: measure ENCODER_COUNTS_PER_REV first (encoder.h)\n", what); break;
    }
}

// Report any fault, then act on one typed command.
void app_poll_commands(void) {
    switch (control_take_fault()) {
    case FAULT_STALL:     printf("# STALL: motor stopped. Check the load and the encoder wires\n"); break;
    case FAULT_WRONG_WAY: printf("# WRONG WAY: motor stopped. Flip ENCODER_INVERT in encoder.c\n"); break;
    case FAULT_NONE:      break;
    }

    serial_cmd_t cmd;
    if (!serial_cmd_poll(&cmd)) return;

    const float *a = cmd.args;
    switch (cmd.type) {
    case CMD_DUTY:  report(control_set_duty(a[0]), "duty", a[0]); break;
    case CMD_SPEED: report(control_set_speed(a[0]), "speed", a[0]); break;
    case CMD_POS:   report(control_set_position(a[0]), "pos", a[0]); break;
    case CMD_GAINS: report(control_set_gains(a[0], a[1], a[2]), "gains, kp =", a[0]); break;
    case CMD_ZERO:  report(control_zero_position(), "zero", 0.0f); break;
    case CMD_STOP:  control_stop(); printf("# stopped\n"); break;
    case CMD_LOG:
        if (s_log != LOG_OFF || a[0] == 0.0f) stop_log();
        if (a[0] != 0.0f) start_log(a[0] == 2.0f ? LOG_RAW : LOG_ON);
        break;
    case CMD_HELP: {
        control_status_t st;
        control_get_status(&st);
        serial_cmd_print_help();
        // tools/run_hil_suite.py reads this line, so keep its format.
        printf("# config counts_per_rev=%d window_ms=%d kp=%.5f ki=%.5f kd=%.5f\n",
               ENCODER_COUNTS_PER_REV, SPEED_WINDOW, (double)st.kp, (double)st.ki, (double)st.kd);
        printf("# now: %s, target %.1f, measured %.1f, count %ld\n", MODE_NAMES[st.mode],
               (double)st.setpoint, (double)st.measured, (long)encoder_get_count());
        break;
    }
    default: printf("# unknown command, try help\n"); break;
    }
}

// ---- Display and LED -------------------------------------------------------

// Draw the status text, then send it a strip at a time.
void app_update_display(void) {
#if ENABLE_OLED
    // One of the 8 strips every 12 ms: a full redraw about 10 times a second,
    // and no single call holds things up for more than a few milliseconds.
    static uint32_t last_ms = 0;
    static int page = 0;
    uint32_t now_ms = to_ms_since_boot(get_absolute_time());
    if (now_ms - last_ms < 12) return;
    last_ms = now_ms;

    if (page == 0) {
        control_status_t st;
        char text[OLED_COLUMNS + 1];
        control_get_status(&st);
        const char *unit = (st.mode == MODE_POSITION) ? "DEG" : "RPM";

        oled_clear();
        snprintf(text, sizeof text, "MODE %s", MODE_NAMES[st.mode]);
        oled_text(0, text);
        snprintf(text, sizeof text, "SET  %.1f %s", (double)st.setpoint, unit);
        oled_text(2, text);
        snprintf(text, sizeof text, "NOW  %.1f %s", (double)st.measured, unit);
        oled_text(3, text);
        snprintf(text, sizeof text, "DUTY %.0f%%", (double)(st.output * 100.0f));
        oled_text(4, text);
        snprintf(text, sizeof text, "P%.4f I%.4f", (double)st.kp, (double)st.ki);
        oled_text(6, text);
        snprintf(text, sizeof text, "D%.5f", (double)st.kd);
        oled_text(7, text);
    }
    oled_send_page(page);
    page = (page + 1) % OLED_PAGES;
#endif
}

// A steady blink shows the program is alive. No sleeping, so nothing waits.
void app_blink_led(void) {
    static uint32_t last_ms = 0;
    static bool on = false;
    uint32_t now_ms = to_ms_since_boot(get_absolute_time());
    if (now_ms - last_ms >= 500) {
        last_ms = now_ms;
        on = !on;
        gpio_put(PICO_DEFAULT_LED_PIN, on);
    }
}
