// pid.h - Discrete PID controller with output clamping and anti-windup.
//
// One instance per loop: one for speed (RPM -> duty), one for position
// (degrees -> duty, or degrees -> speed setpoint if you cascade them).
//
// Named pid_ctrl_t because pid_t already exists in newlib (process id).

#ifndef PID_H
#define PID_H

typedef struct {
    // Gains
    float kp;
    float ki;
    float kd;

    // Fixed sample period in seconds (0.001f for the 1 kHz loop).
    float dt;

    // Output limits, e.g. -1.0f .. +1.0f for a duty cycle.
    float out_min;
    float out_max;

    // Derivative low-pass filter coefficient in [0, 1). 0 = no filtering.
    float d_alpha;

    // Internal state - only pid_update() / pid_reset() should touch these.
    float integrator;
    float prev_measured;
    float d_filtered;
    int   first_run;
} pid_ctrl_t;

// Fill in gains, dt and limits, then reset the state.
void pid_init(pid_ctrl_t *pid, float kp, float ki, float kd,
              float dt, float out_min, float out_max);

// Change gains at runtime (from a serial command). Must not cause a big jump
// in the output - think about what that means for the integrator.
void pid_set_gains(pid_ctrl_t *pid, float kp, float ki, float kd);

// Clear integrator and derivative history (e.g. when the motor is re-enabled).
void pid_reset(pid_ctrl_t *pid);

// Run one control step and return the clamped output in [out_min, out_max].
// Called exactly once per dt.
float pid_update(pid_ctrl_t *pid, float setpoint, float measured);

#endif // PID_H
