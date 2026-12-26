// encoder.h - Quadrature encoder decoding for the N20 motor's Hall encoder.
//
// Two backends, chosen with the CMake option ENCODER_USE_PIO:
//   OFF : GPIO edge interrupts (default)
//   ON  : a PIO state machine counts edges in hardware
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
// Measured on the real motor: 18732 counts over 13 full turns of the output
// shaft = 1441 counts per turn. If you change the motor, measure it again.
// Speed and position control refuse to run if this is 0.
#ifndef ENCODER_COUNTS_PER_REV
#define ENCODER_COUNTS_PER_REV  1441
#endif

// Configure the encoder pins and start counting from 0.
void encoder_init(void);

// Signed position in counts since init/reset. Positive = the direction that
// motor_set(+duty) turns the shaft (set ENCODER_INVERT in encoder.c if it's backwards).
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
