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
    // TODO: 1. Init AIN1, AIN2 and STBY as GPIO outputs, all driven low
    //          (standby + coast, so the motor can't twitch at boot).
    gpio_init(MOTOR_PIN_AIN1);               // 1. use this pin
    gpio_set_dir(MOTOR_PIN_AIN1, GPIO_OUT);  // 2. output
    gpio_put(MOTOR_PIN_AIN1, 0);             // 3. start off

    gpio_init(MOTOR_PIN_AIN2);               // 1. use this pin
    gpio_set_dir(MOTOR_PIN_AIN2, GPIO_OUT);  // 2. output
    gpio_put(MOTOR_PIN_AIN2, 0);             // 3. start off
            
    gpio_init(MOTOR_PIN_STBY);               // 1. use this pin
    gpio_set_dir(MOTOR_PIN_STBY, GPIO_OUT);  // 2. output
    gpio_put(MOTOR_PIN_STBY, 0);             // 3. start off
    // TODO: 2. Set MOTOR_PIN_PWMA to the PWM function and find its slice.
    
    // TODO: 3. Pick the wrap (TOP) value and clock divider so the PWM
    //          frequency is MOTOR_PWM_FREQ_HZ. Write down the maths in
    //          BUILD_LOG.md: f_pwm = f_sys / (clkdiv * (TOP + 1)).
    //          What is f_sys on the RP2350 by default? How many duty
    //          steps (resolution) does your TOP give you?
    // TODO: 4. Start with level 0 and enable the slice.
}

void motor_enable(bool enable) {
    // TODO: Drive STBY high to enable the driver, low for standby.
    (void)enable;
}

void motor_set(float duty) {
    // TODO: 1. Clamp duty to [-1.0, 1.0] and store it in s_duty.
    // TODO: 2. Set AIN1/AIN2 for the direction (see the table in motor.h).
    //          Think about what happens if you switch direction while the
    //          motor is spinning fast.
    // TODO: 3. Convert |duty| into a PWM compare level (0..TOP).
    // TODO: Optional: a small deadband so tiny duties don't just buzz.
    (void)duty;
}

void motor_brake(void) {
    // TODO: AIN1 = 1, AIN2 = 1. Decide what PWMA should be while braking.
}

void motor_coast(void) {
    // TODO: AIN1 = 0, AIN2 = 0, PWM level 0.
}

float motor_get_duty(void) {
    return s_duty;
}
