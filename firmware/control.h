// control.h - The 1 kHz control loop: measure -> decide -> drive.
//
// control_tick() must be called every 1 ms (by a timer interrupt, or by a
// FreeRTOS task). Everything else is called from normal code.

#ifndef CONTROL_H
#define CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#define CONTROL_LOOP_HZ      1000
#define CONTROL_LOOP_DT_S    (1.0f / CONTROL_LOOP_HZ)

// Speed = counts over the last SPEED_WINDOW ticks (ms). Longer is smoother but
// slower to notice a change.
// 20 was chosen from a real recording at about 49 RPM: the reading jumps by
// 1.0 RPM instead of 1.9 RPM at 10 ms, and notices a change only 5 ms later.
#define SPEED_WINDOW         20

// High while control_tick() runs, so a logic analyzer shows the execution time
// (pulse width) and loop period / jitter (rising-edge spacing).
#define LOOP_TIMING_PIN      15

typedef enum { MODE_OFF, MODE_DUTY, MODE_SPEED, MODE_POSITION } control_mode_t;

typedef enum {
    CONTROL_OK = 0,
    CONTROL_BAD_VALUE,      // out of range
    CONTROL_MUST_STOP,      // would jump straight from forward to reverse
    CONTROL_NOT_MEASURED,   // ENCODER_COUNTS_PER_REV is still 0
} control_result_t;

typedef enum { FAULT_NONE, FAULT_STALL, FAULT_WRONG_WAY } control_fault_t;

typedef struct {
    control_mode_t mode;
    float setpoint, measured, output;   // RPM, or degrees in position mode
    float kp, ki, kd;                   // gains of the controller in use
} control_status_t;

typedef struct {
    uint32_t time_us;
    int32_t  count;
    float    setpoint, measured, output;
} control_sample_t;

void control_init(void);   // set up the motor, encoder and controllers (motor off)
void control_tick(void);   // one step of the loop: call every 1 ms

// Each of these switches mode. The motor starts from the next tick.
void             control_stop(void);                    // motor off
control_result_t control_set_duty(float duty);          // fixed power, open loop
control_result_t control_set_speed(float rpm);          // hold a speed (0 = motor off)
control_result_t control_set_position(float degrees);   // turn to an angle and hold it
control_result_t control_zero_position(void);           // call the current angle 0
control_result_t control_set_gains(float kp, float ki, float kd);   // for the mode in use

// A consistent copy of what the loop is doing right now.
void control_get_status(control_status_t *out);

// Why the motor was shut off, once. FAULT_NONE if nothing new happened.
control_fault_t control_take_fault(void);

// Sample log: control_tick() fills it, normal code empties it.
void     control_log_start(void);
void     control_log_stop(void);
bool     control_log_take(control_sample_t *out);   // false when it's empty
uint32_t control_log_dropped(void);                 // samples lost to a full queue

#endif // CONTROL_H
