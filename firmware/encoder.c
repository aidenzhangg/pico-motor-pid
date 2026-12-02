// encoder.c - Quadrature decoding. See encoder.h for the API contract.
//
// Quadrature basics: A and B are square waves 90 degrees apart. The order in
// which they change tells you direction. A 4x decoder looks at every edge on
// both channels and uses the (previous AB, new AB) pair to add +1, -1, or flag
// an error. Draw the 16-entry state table yourself before writing code.

#include "encoder.h"

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"

// 0 = GPIO interrupts (start here), 1 = PIO state machine.
#ifndef ENCODER_USE_PIO
#define ENCODER_USE_PIO 0
#endif

// Shared between the ISR and the control loop. Think about why it is volatile,
// and whether reading a 32-bit value on a Cortex-M33 is atomic.
static volatile int32_t  s_count = 0;
static volatile uint32_t s_errors = 0;

#if ENCODER_USE_PIO == 0
// ---------------------------------------------------------------------------
// Backend A: GPIO edge interrupts
// ---------------------------------------------------------------------------

// Previous 2-bit state (A << 1 | B).
static volatile uint8_t s_prev_state = 0;

// Called by the SDK on every rising AND falling edge of A or B.
static void encoder_gpio_isr(uint gpio, uint32_t events) {
    // TODO(aiden): 1. Read A and B (gpio_get, or read both at once with gpio_get_all).
    // TODO(aiden): 2. Use (s_prev_state, new_state) to decide +1 / -1 / error.
    //                 A lookup table is the usual trick.
    // TODO(aiden): 3. Update s_count / s_errors and save new_state.
    // Keep this short: it may run tens of thousands of times per second.
    (void)gpio;
    (void)events;
}

static void encoder_backend_init(void) {
    // TODO(aiden): 1. gpio_init both pins as inputs. Does the N20 encoder need
    //                 pull-ups? (Check its output type and your scope/LA capture.)
    // TODO(aiden): 2. Read the starting state into s_prev_state.
    // TODO(aiden): 3. Enable rise+fall edge IRQs on both pins with
    //                 gpio_set_irq_enabled_with_callback(). Note there is only ONE
    //                 GPIO callback per core - if you add other GPIO IRQs later
    //                 you'll need to dispatch on `gpio`.
    (void)encoder_gpio_isr;  // remove once it is registered as the callback
}

static int32_t encoder_backend_read(void) {
    return s_count;
}

#else
// ---------------------------------------------------------------------------
// Backend B: PIO state machine
// ---------------------------------------------------------------------------
// TODO(aiden): Write quadrature_encoder.pio, uncomment pico_generate_pio_header
// in CMakeLists.txt, and #include "quadrature_encoder.pio.h" here.
// Read the RP2350 datasheet PIO chapter first. Design question: does the state
// machine keep the count itself (in X) or push edge events to the CPU?

static void encoder_backend_init(void) {
    // TODO(aiden): Load the program, claim a state machine, configure
    //              ENCODER_PIN_A/B as its input pins, and start it.
}

static int32_t encoder_backend_read(void) {
    // TODO(aiden): Get the latest count out of the state machine (RX FIFO).
    //              Make sure a read never blocks the control loop.
    return s_count;
}
#endif

void encoder_init(void) {
    s_count = 0;
    s_errors = 0;
    encoder_backend_init();
}

int32_t encoder_get_count(void) {
    return encoder_backend_read();
}

void encoder_reset(void) {
    // TODO(aiden): Zero the count. For the PIO backend, how do you reset the
    //              count held inside the state machine (or store an offset)?
}

float encoder_counts_to_degrees(int32_t counts) {
    // TODO(aiden): counts -> degrees using ENCODER_COUNTS_PER_REV (guard against 0).
    (void)counts;
    return 0.0f;
}

float encoder_counts_to_rpm(int32_t delta_counts, float dt_s) {
    // TODO(aiden): delta counts over dt_s -> RPM. At 1 kHz a slow motor moves only
    //              a few counts per tick, so the estimate is very quantized. Look
    //              at the result on a plot; consider filtering or a longer window.
    (void)delta_counts;
    (void)dt_s;
    return 0.0f;
}

uint32_t encoder_get_error_count(void) {
    return s_errors;
}
