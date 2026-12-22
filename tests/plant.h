// plant.h - A SIMULATED motor and encoder. Include it in one .c file per test.
//
// First-order model: the speed heads towards (duty x top speed - load), getting
// 63% of the way there every TIME_CONSTANT_S. The numbers are made up. This is
// only good enough to check the logic, not to tune gains for the real motor.

#ifndef PLANT_H
#define PLANT_H

#include <math.h>
#include "control.h"
#include "encoder.h"
#include "motor.h"
#include "pico/stdlib.h"

#define TOP_SPEED_RPM    300.0
#define TIME_CONSTANT_S  0.05

uint32_t stub_pins, stub_time_us;
int stub_pwm_level, stub_pwm_wrap;
gpio_irq_callback_t stub_gpio_callback;
const char *stub_typed;

static double g_rpm = 0, g_counts = 0;
static double g_load_rpm = 0;               // how much the load slows it down
static long   g_edge = 0;
static bool   g_jammed = false;             // the shaft can't turn
static bool   g_swapped = false;            // encoder wired backwards

// Put A and B in the right state for this edge, and fire the interrupt.
static void set_encoder_pins(long edge) {
    static const uint8_t order[4] = { 0, 2, 3, 1 };
    uint8_t s = order[((edge % 4) + 4) % 4];
    gpio_put(ENCODER_PIN_A, s >> 1);
    gpio_put(ENCODER_PIN_B, s & 1);
    stub_gpio_callback(ENCODER_PIN_A, 0);
}

// Move the motor on by 1 ms at a time, running the real control loop each time.
static void run_ms(int ms) {
    while (ms-- > 0) {
        int direction = (int)gpio_get(MOTOR_PIN_AIN1) - (int)gpio_get(MOTOR_PIN_AIN2);
        double duty = gpio_get(MOTOR_PIN_STBY) ? direction * stub_pwm_level / 7500.0 : 0.0;
        double target = duty * TOP_SPEED_RPM;
        if (target > 0) target = fmax(0, target - g_load_rpm);
        if (target < 0) target = fmin(0, target + g_load_rpm);

        g_rpm += (target - g_rpm) * 0.001 / TIME_CONSTANT_S;
        if (g_jammed) g_rpm = 0;

        g_counts += (g_swapped ? -g_rpm : g_rpm) / 60.0 * ENCODER_COUNTS_PER_REV * 0.001;
        while (g_edge < (long)floor(g_counts)) set_encoder_pins(++g_edge);
        while (g_edge > (long)floor(g_counts)) set_encoder_pins(--g_edge);

        stub_time_us += 1000 - stub_time_us % 1000;
        control_tick();
    }
}

#endif // PLANT_H
