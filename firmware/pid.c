// pid.c - PID controller with output limits and anti-windup.
//
//   P: push in proportion to how wrong we are now
//   I: add up past error, so a steady load gets corrected fully
//   D: resist fast changes (kd = 0 unless the data shows a need)

#include "pid.h"

// Keep x between lo and hi.
static float clamp(float x, float lo, float hi) {
    if (x > hi) return hi;
    if (x < lo) return lo;
    return x;
}

// Save the settings and start with an empty memory.
void pid_init(pid_ctrl_t *pid, float kp, float ki, float kd,
              float dt, float out_min, float out_max) {
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->dt = dt;
    pid->out_min = out_min;
    pid->out_max = out_max;
    pid->d_alpha = 0.9f;
    pid_reset(pid);
}

// Change the gains while running.
void pid_set_gains(pid_ctrl_t *pid, float kp, float ki, float kd) {
    // The integrator already holds "ki x error x time" in output units, so
    // changing ki doesn't make the output jump. Changing kp still can, a little.
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    if (ki == 0.0f) pid->integrator = 0.0f;   // P only: forget the old I part
}

// Forget everything from the past.
void pid_reset(pid_ctrl_t *pid) {
    pid->integrator = 0.0f;
    pid->prev_measured = 0.0f;
    pid->d_filtered = 0.0f;
    pid->first_run = 1;
}

// One control step: where we want to be and where we are -> how hard to push.
float pid_update(pid_ctrl_t *pid, float setpoint, float measured) {
    float error = setpoint - measured;

    // P
    float p = pid->kp * error;

    // D, from the measurement (not the error), so a new setpoint causes no kick.
    if (pid->first_run) {
        pid->prev_measured = measured;
        pid->first_run = 0;
    }
    float rate = (measured - pid->prev_measured) / pid->dt;
    pid->prev_measured = measured;
    pid->d_filtered = pid->d_alpha * pid->d_filtered + (1.0f - pid->d_alpha) * rate;
    float d = -pid->kd * pid->d_filtered;

    // I: work out the new total, but don't save it yet.
    float new_integrator = pid->integrator + pid->ki * error * pid->dt;
    float out = p + new_integrator + d;

    // Anti-windup: if the output is already at its limit and the error would
    // push it further past, don't save the new total.
    int stuck_high = (out > pid->out_max) && (error > 0.0f);
    int stuck_low  = (out < pid->out_min) && (error < 0.0f);
    if (!stuck_high && !stuck_low) {
        pid->integrator = new_integrator;
    }

    return clamp(out, pid->out_min, pid->out_max);
}
