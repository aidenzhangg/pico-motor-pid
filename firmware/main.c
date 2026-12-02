// main.c - Entry point.
//
// Right now this only proves the toolchain works: it blinks the on-board LED
// and prints a heartbeat over USB serial. Open the serial port (115200 baud;
// the value doesn't matter for USB CDC) and you should see a line every second.
//
// The control-loop skeleton below is yours to fill in, phase by phase.

#include <stdio.h>
#include "pico/stdlib.h"

#include "motor.h"
#include "encoder.h"
#include "pid.h"
#include "serial_cmd.h"

// Fixed control rate.
#define CONTROL_LOOP_HZ      1000
#define CONTROL_LOOP_DT_S    (1.0f / CONTROL_LOOP_HZ)

// Toggled at the start of every control tick so the logic analyzer can
// measure the loop rate and jitter (README stats). See docs/wiring.md.
#define LOOP_TIMING_PIN      15

#ifndef PICO_DEFAULT_LED_PIN
#error "This board has no default LED pin defined - check PICO_BOARD is pico2"
#endif

// TODO(aiden): Phase 3 - the 1 kHz control tick.
// Plan: use add_repeating_timer_us(-1000, ...) (negative = period measured
// start-to-start, so the rate doesn't drift) or a hardware alarm. Inside the
// callback, keep the work small and bounded:
//   1. gpio_xor_mask(1u << LOOP_TIMING_PIN)   // timing probe for the LA
//   2. read encoder, compute speed / position
//   3. pid_update(...)
//   4. motor_set(output)
//   5. stash (time_ms, setpoint, measured, output) for main() to print
// Do NOT printf() from the timer callback - USB serial can block. Print from
// the main loop instead (a small ring buffer, or just the latest sample).
//
// static bool control_tick(struct repeating_timer *t) { ... return true; }

int main(void) {
    stdio_init_all();

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    // TODO(aiden): Phase 1 - init LOOP_TIMING_PIN as an output.
    // TODO(aiden): Phase 1 - motor_init(); serial_cmd_init();
    // TODO(aiden): Phase 2 - encoder_init();
    // TODO(aiden): Phase 3 - pid_init(...) for speed and position; start the timer.

    uint32_t beat = 0;
    while (true) {
        gpio_put(PICO_DEFAULT_LED_PIN, beat & 1u);
        printf("# alive %lu, uptime %lu ms\n",
               (unsigned long)beat,
               (unsigned long)to_ms_since_boot(get_absolute_time()));
        beat++;
        sleep_ms(500);

        // TODO(aiden): Replace sleep_ms() with a non-blocking loop:
        //   - serial_cmd_poll(&cmd) and act on the command
        //   - if logging, print the latest CSV sample(s)
        //   - blink the LED on a timer instead of sleeping
    }
}
