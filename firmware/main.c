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

// Driven high when the control callback starts and low when it ends, so the
// logic analyzer shows execution time (pulse width) and loop period / jitter
// (rising-edge spacing). README stats; see docs/wiring.md.
#define LOOP_TIMING_PIN      15

#ifndef PICO_DEFAULT_LED_PIN
#error "This board has no default LED pin defined - check PICO_BOARD is pico2"
#endif

// TODO: Phase 3 - the 1 kHz control tick.
// Plan: use add_repeating_timer_us(-1000, ...) (negative = period measured
// start-to-start, so the rate doesn't drift) or a hardware alarm. Inside the
// callback, keep the work small and bounded:
//   1. LOOP_TIMING_PIN high                   // timing probe: start
//   2. read encoder, compute speed (window chosen in Phase 2)
//   3. pid_update(...) - P, then PI; D only if the data shows a need
//   4. motor_set(output)
//   5. stash (time_ms, setpoint, measured, output) for main() to print
//   6. LOOP_TIMING_PIN low                    // timing probe: end
// Measure it with logging off and with logging on.
// Do NOT printf() from the timer callback - USB serial can block. Print from
// the main loop instead (a small ring buffer, or just the latest sample).
//
// static bool control_tick(struct repeating_timer *t) { ... return true; }

int main(void) {
    stdio_init_all();

    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    // TODO: Phase 1 - init LOOP_TIMING_PIN as an output.
    // TODO: Phase 1 - motor_init(); serial_cmd_init();
    // TODO: Phase 2 - encoder_init();
    // TODO: Phase 2 - a raw log mode that prints time_us,count every tick, for
    //       tools/compare_speed_estimators.py (speed-estimator trade-off).
    // TODO: Phase 3 - pid_init(...) for speed; start the timer.
    // TODO: Phase 5 - position control (second release).

    uint32_t beat = 0;
    while (true) {
        gpio_put(PICO_DEFAULT_LED_PIN, beat & 1u);
        printf("# alive %lu, uptime %lu ms\n",
               (unsigned long)beat,
               (unsigned long)to_ms_since_boot(get_absolute_time()));
        beat++;
        sleep_ms(500);

        // TODO: Replace sleep_ms() with a non-blocking loop:
        //   - serial_cmd_poll(&cmd) and act on the command
        //   - if logging, print the latest CSV sample(s)
        //   - blink the LED on a timer instead of sleeping
    }
}
