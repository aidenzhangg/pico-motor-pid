// test_control.c - Runs the real control loop against a SIMULATED motor.
#include "check.h"
#include "control.h"
#include "encoder.h"
#include "motor.h"
#include "pico/stdlib.h"

#include "plant.h"

static void stop_and_wait(void) { control_stop(); run_ms(600); }

// ---- Tests -----------------------------------------------------------------

static void test_motor_driver(void) {
    CHECK(stub_pwm_wrap == 7499);
    CHECK(!gpio_get(MOTOR_PIN_STBY));                       // off at power-up
    motor_set(0.5f);
    CHECK(stub_pwm_level == 3750 && gpio_get(MOTOR_PIN_AIN1) && !gpio_get(MOTOR_PIN_AIN2));
    motor_set(-0.25f);
    CHECK(stub_pwm_level == 1875 && !gpio_get(MOTOR_PIN_AIN1) && gpio_get(MOTOR_PIN_AIN2));
    motor_set(9.0f);
    CHECK(stub_pwm_level == 7500 && motor_get_duty() == 1.0f);
    motor_brake();
    CHECK(gpio_get(MOTOR_PIN_AIN1) && gpio_get(MOTOR_PIN_AIN2) && motor_get_duty() == 0.0f);
    motor_set(0.0f);
    CHECK(stub_pwm_level == 0 && !gpio_get(MOTOR_PIN_AIN1) && !gpio_get(MOTOR_PIN_AIN2));
}

static void test_open_loop_drops_under_load(void) {
    CHECK(control_set_duty(0.4f) == CONTROL_OK);
    run_ms(600);
    CHECK_NEAR(g_rpm, 120, 1);
    CHECK(control_set_duty(-0.4f) == CONTROL_MUST_STOP);
    g_load_rpm = 40;
    run_ms(600);
    CHECK(g_rpm < 85);
    g_load_rpm = 0;
    stop_and_wait();
}

static void test_speed_recovers_under_load(void) {
    CHECK(control_set_speed(120) == CONTROL_OK);
    run_ms(4000);
    CHECK_NEAR(g_rpm, 120, 2.5);
    g_load_rpm = 40;
    run_ms(100);
    CHECK(g_rpm < 115);                                     // dips first
    run_ms(4000);
    CHECK_NEAR(g_rpm, 120, 2.5);                            // then comes back
    g_load_rpm = 0;
    stop_and_wait();

    CHECK(control_set_speed(-100) == CONTROL_OK);
    run_ms(4000);
    CHECK_NEAR(g_rpm, -100, 2.5);
    stop_and_wait();
}

static void test_no_windup(void) {
    control_set_speed(500);                                 // faster than it can go
    run_ms(5000);
    CHECK(motor_get_duty() == 1.0f);
    control_set_speed(120);
    run_ms(1500);
    CHECK_NEAR(g_rpm, 120, 8);
    stop_and_wait();
}

static void test_position(void) {
    encoder_reset();
    CHECK(control_set_position(90) == CONTROL_OK);
    run_ms(3000);
    CHECK_NEAR(encoder_counts_to_degrees(encoder_get_count()), 90, 2);
    CHECK(control_set_speed(NAN) == CONTROL_BAD_VALUE);
    CHECK(control_zero_position() == CONTROL_MUST_STOP);
    control_set_position(-45);
    run_ms(3000);
    CHECK_NEAR(encoder_counts_to_degrees(encoder_get_count()), -45, 2);
    CHECK(control_take_fault() == FAULT_NONE);
    stop_and_wait();
}

static void test_speed_zero_always_stops(void) {
    control_status_t st;
    control_set_duty(0.5f);
    run_ms(100);
    CHECK(control_set_speed(0) == CONTROL_OK);
    control_get_status(&st);
    CHECK(st.mode == MODE_OFF && stub_pwm_level == 0 && !gpio_get(MOTOR_PIN_STBY));
    stop_and_wait();
}

static void test_faults(void) {
    control_status_t st;
    g_jammed = true;
    control_set_speed(200);
    run_ms(3000);
    control_get_status(&st);
    CHECK(st.mode == MODE_OFF && !gpio_get(MOTOR_PIN_STBY));
    CHECK(control_take_fault() == FAULT_STALL);
    CHECK(control_take_fault() == FAULT_NONE);              // reported once
    g_jammed = false;

    g_swapped = true;                                       // encoder wired backwards
    control_set_speed(120);
    run_ms(3000);
    CHECK(control_take_fault() == FAULT_WRONG_WAY);
    g_swapped = false;
    stop_and_wait();
}

static void test_log_queue(void) {
    control_sample_t s;
    int n = 0;
    control_log_start();
    run_ms(1100);                                           // 76 more than fit
    CHECK(control_log_dropped() == 76);
    while (control_log_take(&s)) n++;
    CHECK(n == 1024);
    control_log_stop();
    run_ms(10);
    CHECK(!control_log_take(&s));
}

int main(void) {
    control_init();
    test_motor_driver();
    test_open_loop_drops_under_load();
    test_speed_recovers_under_load();
    test_no_windup();
    test_position();
    test_speed_zero_always_stops();
    test_faults();
    test_log_queue();
    return CHECK_REPORT();
}
