// encoder.c - Quadrature decoding. See encoder.h for the API contract.
//
// A and B are two on/off signals, slightly out of step. Which one changes
// first tells you the direction. We count every change on both (4x decoding).

#include "encoder.h"

#include "pico/stdlib.h"

#ifndef ENCODER_USE_PIO
#define ENCODER_USE_PIO 0
#endif

// Set to 1 if the count goes down when motor_set(+duty) turns the shaft.
#ifndef ENCODER_INVERT
#define ENCODER_INVERT 0
#endif

// Both encoder pins are inputs.
static void init_pins(void) {
    const uint pins[] = { ENCODER_PIN_A, ENCODER_PIN_B };
    for (int i = 0; i < 2; i++) {
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_IN);
        gpio_pull_up(pins[i]);   // gives a clean "high" if the sensor only pulls low
    }
}

#if !ENCODER_USE_PIO
// ---- Backend A: GPIO edge interrupts ---------------------------------------

#include "quadrature.h"

// volatile: the interrupt changes these behind the main code's back.
static volatile int32_t  s_count = 0;
static volatile uint32_t s_errors = 0;
static volatile uint8_t  s_prev_state = 0;

// Read A and B at the same instant and pack them into one number, 0..3.
static uint8_t read_state(void) {
    uint32_t pins = gpio_get_all();
    uint8_t a = (pins >> ENCODER_PIN_A) & 1u;
    uint8_t b = (pins >> ENCODER_PIN_B) & 1u;
    return (uint8_t)((a << 1) | b);
}

// The hardware calls this every time A or B changes. Keep it short.
static void encoder_gpio_isr(uint gpio, uint32_t events) {
    (void)gpio;
    (void)events;

    uint8_t now = read_state();
    int8_t step = quadrature_step(s_prev_state, now);

    if (step == QUAD_INVALID) {
        s_errors = s_errors + 1;
    } else {
        // Unsigned addition, so passing the largest number wraps around safely.
        s_count = (int32_t)((uint32_t)s_count + (uint32_t)(int32_t)step);
    }
    s_prev_state = now;
}

// Start from the pins' real state, then ask to be called on every change.
static void backend_init(void) {
    s_count = 0;
    s_errors = 0;
    s_prev_state = read_state();

    const uint32_t both_edges = GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL;
    gpio_set_irq_enabled_with_callback(ENCODER_PIN_A, both_edges, true, encoder_gpio_isr);
    gpio_set_irq_enabled(ENCODER_PIN_B, both_edges, true);   // shares the same callback
}

static int32_t backend_read(void) {
    return s_count;   // one 32-bit read can't be interrupted halfway
}

uint32_t encoder_get_error_count(void) {
    return s_errors;
}

#else
// ---- Backend B: PIO state machine ------------------------------------------

#include "hardware/pio.h"
#include "quadrature_encoder.pio.h"

static const PIO  s_pio = pio0;
static uint       s_sm = 0;

// Load the program into the PIO block and start it.
static void backend_init(void) {
    pio_add_program(s_pio, &quadrature_encoder_program);
    s_sm = (uint)pio_claim_unused_sm(s_pio, true);
    quadrature_encoder_program_init(s_pio, s_sm, ENCODER_PIN_A);
}

static int32_t backend_read(void) {
    // The FIFO may hold old counts. Skip those, then take the next fresh one,
    // which the state machine sends within about 0.1 microseconds.
    uint stale = pio_sm_get_rx_fifo_level(s_pio, s_sm);
    int32_t count = 0;
    for (uint i = 0; i <= stale; i++) {
        count = (int32_t)pio_sm_get_blocking(s_pio, s_sm);
    }
    return count;
}

uint32_t encoder_get_error_count(void) {
    return 0;   // the PIO program skips invalid changes without counting them
}
#endif

// ---- Shared by both backends -----------------------------------------------

static int32_t s_zero = 0;   // the raw count that we call 0

void encoder_init(void) {
    init_pins();
    backend_init();
    s_zero = 0;
}

int32_t encoder_get_count(void) {
    uint32_t count = (uint32_t)backend_read() - (uint32_t)s_zero;
    return (int32_t)(ENCODER_INVERT ? 0u - count : count);
}

// The hardware count keeps running; we just remember where "0" is.
void encoder_reset(void) {
    s_zero = backend_read();
}

// Example: 700 counts at 1400 per turn = half a turn = 180 degrees.
float encoder_counts_to_degrees(int32_t counts) {
    if (ENCODER_COUNTS_PER_REV == 0) return 0.0f;   // not measured yet
    return (float)counts * 360.0f / (float)ENCODER_COUNTS_PER_REV;
}

// Example: 28 counts in 0.01 s at 1400 per turn = 2 turns per second = 120 RPM.
float encoder_counts_to_rpm(int32_t delta_counts, float dt_s) {
    if (ENCODER_COUNTS_PER_REV == 0 || dt_s <= 0.0f) return 0.0f;
    float turns = (float)delta_counts / (float)ENCODER_COUNTS_PER_REV;
    return turns / dt_s * 60.0f;   // turns per second -> turns per minute
}
