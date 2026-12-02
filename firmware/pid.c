// pid.c - Discrete PID controller. See pid.h for the API contract.
//
// Before writing code, decide and note in BUILD_LOG.md:
//   - Derivative on error or on measurement? (Hint: what happens to the D term
//     at the instant the setpoint steps?)
//   - Which anti-windup method? Clamping/conditional integration, or
//     back-calculation? Why does windup happen at all with a saturated motor?
//   - Where does dt go: in the gains, or in the update maths?

#include "pid.h"

void pid_init(pid_ctrl_t *pid, float kp, float ki, float kd,
              float dt, float out_min, float out_max) {
    // TODO(aiden): Store gains, dt and limits; pick a default d_alpha; call pid_reset().
    (void)pid; (void)kp; (void)ki; (void)kd;
    (void)dt; (void)out_min; (void)out_max;
}

void pid_set_gains(pid_ctrl_t *pid, float kp, float ki, float kd) {
    // TODO(aiden): Update gains without a bump in the output.
    (void)pid; (void)kp; (void)ki; (void)kd;
}

void pid_reset(pid_ctrl_t *pid) {
    // TODO(aiden): Zero the integrator and derivative state; set first_run so the
    //              first update doesn't compute a derivative from garbage.
    (void)pid;
}

float pid_update(pid_ctrl_t *pid, float setpoint, float measured) {
    // TODO(aiden): 1. error = setpoint - measured
    // TODO(aiden): 2. P term
    // TODO(aiden): 3. I term with anti-windup (stop integrating, or bleed the
    //                 integrator back, when the output is saturated)
    // TODO(aiden): 4. D term (filtered with d_alpha)
    // TODO(aiden): 5. Sum, clamp to [out_min, out_max], return.
    // Keep it float-only and allocation-free: it runs 1000 times a second.
    (void)pid; (void)setpoint; (void)measured;
    return 0.0f;
}
