// main.c - Bare-metal entry point.
//
// Two things happen at once:
//   on_timer()     every 1 ms, from a timer interrupt: the control loop
//   the main loop  the rest of the time: commands, logging, display, LED

#include <stdio.h>
#include "pico/stdlib.h"

#include "app.h"
#include "control.h"

static bool on_timer(struct repeating_timer *t) {
    (void)t;
    control_tick();
    return true;   // keep repeating
}

int main(void) {
    app_init();

    // Negative = measure from start to start, so the rate doesn't drift.
    static struct repeating_timer timer;
    if (!add_repeating_timer_us(-1000000 / CONTROL_LOOP_HZ, on_timer, NULL, &timer)) {
        while (true) {
            printf("# could not start the control timer\n");
            sleep_ms(1000);
        }
    }

    // Nothing in this loop may wait for long.
    while (true) {
        app_poll_commands();
        app_print_samples();
        app_update_display();
        app_blink_led();
    }
}
