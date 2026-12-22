// motor.c - TB6612FNG H-bridge driver.
//
// The driver chip is told three things:
//   direction -> AIN1 / AIN2     speed -> PWMA     on/off -> STBY

#include "motor.h"

#include "pico/stdlib.h"
#include "hardware/pwm.h"

// 150 MHz clock / 20 kHz = 7500 ticks per PWM cycle, counted 0..7499.
#define PWM_CLOCK_HZ  150000000u
#define PWM_TICKS     (PWM_CLOCK_HZ / MOTOR_PWM_FREQ_HZ)
#define PWM_TOP       (PWM_TICKS - 1u)

// Last commanded duty, clamped to [-1, 1].
static float s_duty = 0.0f;

// Set one pin up as an output that starts low.
static void init_output_low(uint pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    gpio_put(pin, 0);
}

// Set up all four pins and start the PWM at 0%, with the driver asleep.
void motor_init(void) {
    init_output_low(MOTOR_PIN_AIN1);
    init_output_low(MOTOR_PIN_AIN2);
    init_output_low(MOTOR_PIN_STBY);

    gpio_set_function(MOTOR_PIN_PWMA, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(MOTOR_PIN_PWMA);

    pwm_set_wrap(slice, PWM_TOP);
    pwm_set_clkdiv(slice, 1.0f);
    pwm_set_gpio_level(MOTOR_PIN_PWMA, 0);   // no power before we start counting
    pwm_set_enabled(slice, true);

    s_duty = 0.0f;
}

// STBY is the driver chip's on/off switch: 1 = on, 0 = asleep.
void motor_enable(bool enable) {
    gpio_put(MOTOR_PIN_STBY, enable);
}

// Set direction and power together: -1 = full reverse, 0 = off, 1 = full forward.
void motor_set(float duty) {
    // 1. Clamp, so a bad number can never ask for more than full power.
    if (duty > 1.0f)  duty = 1.0f;
    if (duty < -1.0f) duty = -1.0f;

    // 2. Zero means coast (this driver's choice of "stop").
    if (duty == 0.0f) {
        motor_coast();
        return;
    }

    // 3. The sign picks the direction.
    bool forward = duty > 0.0f;
    gpio_put(MOTOR_PIN_AIN1, forward);
    gpio_put(MOTOR_PIN_AIN2, !forward);

    // 4. The size picks the speed: 0.5 -> 3750 of 7500 ticks on.
    float size = forward ? duty : -duty;
    pwm_set_gpio_level(MOTOR_PIN_PWMA, (uint16_t)(size * PWM_TICKS));

    s_duty = duty;
}

// Both inputs high joins the motor's two wires, so it fights its own motion.
void motor_brake(void) {
    gpio_put(MOTOR_PIN_AIN1, 1);
    gpio_put(MOTOR_PIN_AIN2, 1);
    pwm_set_gpio_level(MOTOR_PIN_PWMA, 0);
    s_duty = 0.0f;
}

// Both inputs low disconnects the motor, so it slows down by itself.
void motor_coast(void) {
    gpio_put(MOTOR_PIN_AIN1, 0);
    gpio_put(MOTOR_PIN_AIN2, 0);
    pwm_set_gpio_level(MOTOR_PIN_PWMA, 0);
    s_duty = 0.0f;
}

// What the motor was last told to do (not a measurement).
float motor_get_duty(void) {
    return s_duty;
}
