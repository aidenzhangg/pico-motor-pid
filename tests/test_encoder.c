// test_encoder.c - encoder.c with fake pins: edges, direction, wrap-around.
#include "check.h"
#include "encoder.c"

uint32_t stub_pins, stub_time_us;
int stub_pwm_level, stub_pwm_wrap;
gpio_irq_callback_t stub_gpio_callback;
const char *stub_typed;

static int g_step = 0;

// Set the pins to one of the 4 positions in the forward order.
static void go_to(int step) {
    static const uint8_t order[4] = { 0, 2, 3, 1 };
    uint8_t s = order[step & 3];
    gpio_put(ENCODER_PIN_A, s >> 1);
    gpio_put(ENCODER_PIN_B, s & 1);
    stub_gpio_callback(ENCODER_PIN_A, 0);
    g_step = step;
}
static void turn(int steps) {
    for (; steps > 0; steps--) go_to(g_step + 1);
    for (; steps < 0; steps++) go_to(g_step - 1);
}

int main(void) {
    encoder_init();

    turn(1000);                                     // every kind of edge, forward
    CHECK(encoder_get_count() == 1000);
    turn(-1500);                                    // reverse, through zero
    CHECK(encoder_get_count() == -500);
    for (int i = 0; i < 100; i++) { turn(1); turn(-1); }   // shaking on one edge
    CHECK(encoder_get_count() == -500);
    CHECK(encoder_get_error_count() == 0);

    go_to(g_step);                                  // interrupt with no change
    CHECK(encoder_get_count() == -500);
    go_to(g_step + 2);                              // both changed at once
    CHECK(encoder_get_count() == -500 && encoder_get_error_count() == 1);

    encoder_reset();
    CHECK(encoder_get_count() == 0);
    turn(-3);
    CHECK(encoder_get_count() == -3);

    s_count = INT32_MAX - 5;                        // about to run out of numbers
    encoder_reset();
    turn(20);
    CHECK(s_count < 0);                             // the raw count wrapped around
    CHECK(encoder_get_count() == 20);               // but the answer is still right
    turn(-40);
    CHECK(encoder_get_count() == -20);

    CHECK_NEAR(encoder_counts_to_degrees(700), 180, 1e-3);
    CHECK_NEAR(encoder_counts_to_rpm(28, 0.01f), 120, 1e-3);
    CHECK_NEAR(encoder_counts_to_rpm(-28, 0.01f), -120, 1e-3);
    CHECK(encoder_counts_to_rpm(28, 0.0f) == 0.0f); // no dividing by zero
    return CHECK_REPORT();
}
