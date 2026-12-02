// motor.h - TB6612FNG H-bridge driver (channel A only).
//
// The TB6612FNG takes one PWM input (speed) and two direction inputs per channel:
//
//   AIN1 AIN2 PWMA | Result
//   ---- ---- ---- | -----------------------------
//    1    0   PWM  | forward, speed = duty cycle
//    0    1   PWM  | reverse, speed = duty cycle
//    1    1    x   | short brake (motor terminals shorted)
//    0    0    x   | coast (outputs high-impedance)
//   STBY = 0       | whole chip in standby, outputs off
//
// Pin numbers are GPIO numbers (GPx), not physical pin numbers. See docs/wiring.md.

#ifndef MOTOR_H
#define MOTOR_H

#include <stdbool.h>

#define MOTOR_PIN_PWMA  16   // PWM slice 0, channel A
#define MOTOR_PIN_AIN1  17
#define MOTOR_PIN_AIN2  18
#define MOTOR_PIN_STBY  19

// 20 kHz is above human hearing (no whine) and well under the TB6612's 100 kHz max.
#define MOTOR_PWM_FREQ_HZ  20000u

// Set up the GPIOs and the PWM slice for MOTOR_PIN_PWMA. Leaves the motor stopped
// (coasting) and the driver in standby, so nothing moves until motor_enable(true).
void motor_init(void);

// Take the TB6612FNG out of standby (true) or put it into standby (false).
void motor_enable(bool enable);

// Command the motor with a signed duty cycle in [-1.0, +1.0].
//   > 0 : forward,  < 0 : reverse,  0 : stop (pick brake or coast and document it)
// Values outside the range must be clamped, never wrapped.
void motor_set(float duty);

// Actively brake: AIN1 = AIN2 = 1. Stops faster than coasting.
void motor_brake(void);

// Coast: AIN1 = AIN2 = 0. The motor spins down freely.
void motor_coast(void);

// Return the last duty cycle passed to motor_set() (after clamping).
float motor_get_duty(void);

#endif // MOTOR_H
