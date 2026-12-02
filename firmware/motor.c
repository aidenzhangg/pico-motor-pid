// motor.c - TB6612FNG H-bridge driver. See motor.h for the truth table.
//
// Useful SDK docs: hardware_pwm (pwm_gpio_to_slice_num, pwm_set_wrap,
// pwm_set_clkdiv, pwm_set_chan_level, pwm_set_enabled) and hardware_gpio.
// Check the PWM output on the logic analyzer before connecting the motor.

#include "motor.h"

#include "pico/stdlib.h"
#include "hardware/pwm.h"

// Last commanded duty, clamped to [-1, 1].
static float s_duty = 0.0f;

void motor_init(void) {
    // TODO(aiden): 1. Init AIN1, AIN2 and STBY as GPIO outputs, all driven low
    //                 (standby + coast, so the motor can't twitch at boot).
    // TODO(aiden): 2. Set MOTOR_PIN_PWMA to the PWM function and find its slice.
    // TODO(aiden): 3. Pick the wrap (TOP) value and clock divider so the PWM
    //                 frequency is MOTOR_PWM_FREQ_HZ. Write down the maths in
    //                 BUILD_LOG.md: f_pwm = f_sys / (clkdiv * (TOP + 1)).
    //                 What is f_sys on the RP2350 by default? How many duty
    //                 steps (resolution) does your TOP give you?
    // TODO(aiden): 4. Start with level 0 and enable the slice.
}

void motor_enable(bool enable) {
    // TODO(aiden): Drive STBY high to enable the driver, low for standby.
    (void)enable;
}

void motor_set(float duty) {
    // TODO(aiden): 1. Clamp duty to [-1.0, 1.0] and store it in s_duty.
    // TODO(aiden): 2. Set AIN1/AIN2 for the direction (see the table in motor.h).
    //                 Think about what happens if you switch direction while the
    //                 motor is spinning fast.
    // TODO(aiden): 3. Convert |duty| into a PWM compare level (0..TOP).
    // TODO(aiden): Optional: a small deadband so tiny duties don't just buzz.
    (void)duty;
}

void motor_brake(void) {
    // TODO(aiden): AIN1 = 1, AIN2 = 1. Decide what PWMA should be while braking.
}

void motor_coast(void) {
    // TODO(aiden): AIN1 = 0, AIN2 = 0, PWM level 0.
}

float motor_get_duty(void) {
    return s_duty;
}
