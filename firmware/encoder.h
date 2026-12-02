// encoder.h - Quadrature encoder decoding for the N20 motor's Hall encoder.
//
// Two backends, chosen at compile time in encoder.c:
//   ENCODER_USE_PIO = 0 : GPIO edge interrupts (Phase 2a, write this first)
//   ENCODER_USE_PIO = 1 : a PIO state machine counts edges in hardware (Phase 2b)
// The public API below must behave the same for both.

#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>

// The PIO version needs A and B on consecutive GPIOs (B = A + 1).
#define ENCODER_PIN_A  20
#define ENCODER_PIN_B  21

// Counts per revolution of the OUTPUT shaft (after the gearbox), in 4x decoding
// (every edge of A and B counted).
//   counts/rev = (encoder pulses per motor rev) * 4 * (gear ratio)
// TODO(aiden): Work this out from the motor's listing, then MEASURE it (turn the
// shaft exactly 10 turns by hand, read the count). It goes in the README stats.
// It is 0 until you measure it - guard against dividing by it.
#define ENCODER_COUNTS_PER_REV  0

// Configure the encoder pins and start counting from 0.
void encoder_init(void);

// Signed position in counts since init/reset. Positive = the direction that
// motor_set(+duty) turns the shaft (swap A/B in software if it's backwards).
// Must be safe to call from the 1 kHz control loop (no tearing, no blocking).
int32_t encoder_get_count(void);

// Set the count back to 0.
void encoder_reset(void);

// Convert counts to output-shaft degrees using ENCODER_COUNTS_PER_REV.
float encoder_counts_to_degrees(int32_t counts);

// Convert a change in counts over dt_s seconds into output-shaft RPM.
float encoder_counts_to_rpm(int32_t delta_counts, float dt_s);

// Number of invalid transitions seen (both A and B changed at once). Useful for
// checking noise / missed edges at high speed. The PIO version may return 0.
uint32_t encoder_get_error_count(void);

#endif // ENCODER_H
