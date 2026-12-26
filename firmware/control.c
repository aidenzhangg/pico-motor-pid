// control.c - The 1 kHz control loop. See control.h.

#include "control.h"

#include <math.h>
#include <stddef.h>
#include "pico/stdlib.h"
#include "hardware/sync.h"

#include "encoder.h"
#include "motor.h"
#include "pid.h"

// Speed gains: tuned on the real motor at 30, 120 and 180 RPM (no load).
// TODO: tune the position gains. They are still starting guesses.
#define SPEED_KP     0.006f    // duty per RPM of error
#define SPEED_KI     0.080f    // duty per RPM of error, per second
#define SPEED_KD     0.0f      // off unless the data shows a need
#define POSITION_KP  0.010f    // duty per degree of error
#define POSITION_KI  0.010f
#define POSITION_KD  0.0004f

#define SPEED_LIMIT_RPM      1000.0f
#define POSITION_LIMIT_DEG   36000.0f
#define POSITION_MAX_DUTY    0.6f      // gentler, because it can reverse
#define POSITION_DEADBAND    1.0f      // close enough: brake instead of buzzing

// Shut off after this many ticks of pushing hard with a bad result.
#define FAULT_TICKS          500
#define FAULT_MIN_DUTY       0.3f

// ---- Shared between control_tick() and normal code -------------------------

static volatile control_mode_t  s_mode = MODE_OFF;
static volatile float           s_setpoint = 0.0f;
static volatile float           s_measured = 0.0f;
static volatile control_fault_t s_fault = FAULT_NONE;
static pid_ctrl_t               s_speed_pid;
static pid_ctrl_t               s_position_pid;

// Only control_tick() uses these.
static int32_t s_history[SPEED_WINDOW];
static int     s_history_i = 0;
static int     s_bad_ticks = 0;

// ---- Sample queue: one writer (control_tick), one reader (normal code) -----

#define QUEUE_SIZE 1024   // about 1 second of samples; must be a power of 2
static control_sample_t  s_queue[QUEUE_SIZE];
static volatile uint32_t s_head = 0;      // next slot to write
static volatile uint32_t s_tail = 0;      // next slot to read
static volatile uint32_t s_dropped = 0;
static volatile bool     s_logging = false;

// Add a sample. Called from the control loop, so it must never wait.
static void queue_put(const control_sample_t *s) {
    if (s_head - s_tail >= QUEUE_SIZE) {  // full: drop it, never wait
        s_dropped = s_dropped + 1;
        return;
    }
    s_queue[s_head % QUEUE_SIZE] = *s;
    __dmb();                              // finish the write before announcing it
    s_head = s_head + 1;
}

// Take the oldest sample out.
bool control_log_take(control_sample_t *out) {
    if (s_tail == s_head) return false;   // empty
    __dmb();
    *out = s_queue[s_tail % QUEUE_SIZE];
    __dmb();
    s_tail = s_tail + 1;
    return true;
}

void control_log_start(void) {
    s_logging = false;
    s_tail = s_head;                      // throw away old samples
    s_dropped = 0;
    s_logging = true;
}

void control_log_stop(void) {
    s_logging = false;
}

uint32_t control_log_dropped(void) {
    return s_dropped;
}

// ---- The loop itself -------------------------------------------------------

// Motor off and driver asleep.
static void shut_off(void) {
    s_mode = MODE_OFF;
    motor_coast();
    motor_enable(false);
}

// How far the count moved over the last SPEED_WINDOW ticks.
static int32_t counts_moved(int32_t count) {
    // Unsigned subtraction stays correct even if the count wraps around.
    int32_t moved = (int32_t)((uint32_t)count - (uint32_t)s_history[s_history_i]);
    s_history[s_history_i] = count;
    s_history_i = (s_history_i + 1) % SPEED_WINDOW;
    return moved;
}

// One step of position control. Close to the target it brakes and holds, because
// tiny corrections would only make the motor buzz.
static void drive_position(float degrees) {
    float duty = pid_update(&s_position_pid, s_setpoint, degrees);
    if (fabsf(s_setpoint - degrees) <= POSITION_DEADBAND) {
        s_position_pid.integrator = 0.0f;
        motor_brake();
    } else {
        motor_set(duty);
    }
}

// Pushing hard but not moving (jammed, or encoder unplugged), or moving the
// opposite way (encoder A/B swapped): stop before something overheats.
static void check_for_faults(int32_t moved) {
    float duty = motor_get_duty();
    bool pushing = fabsf(duty) >= FAULT_MIN_DUTY;
    bool wrong_way = (float)moved * duty < 0.0f;

    if (!pushing || (moved != 0 && !wrong_way)) {
        s_bad_ticks = 0;
        return;
    }
    if (++s_bad_ticks >= FAULT_TICKS) {
        s_bad_ticks = 0;
        shut_off();
        s_fault = wrong_way ? FAULT_WRONG_WAY : FAULT_STALL;
    }
}

void control_tick(void) {
    gpio_put(LOOP_TIMING_PIN, 1);         // timing probe: start

    // 1. Measure
    uint32_t now = time_us_32();
    int32_t count = encoder_get_count();
    int32_t moved = counts_moved(count);
    control_mode_t mode = s_mode;

    s_measured = (mode == MODE_POSITION)
        ? encoder_counts_to_degrees(count)
        : encoder_counts_to_rpm(moved, SPEED_WINDOW * CONTROL_LOOP_DT_S);

    // 2. Decide and drive (in duty mode the motor is already set)
    if (mode == MODE_SPEED) {
        motor_set(pid_update(&s_speed_pid, s_setpoint, s_measured));
    } else if (mode == MODE_POSITION) {
        drive_position(s_measured);
    }
    if (mode == MODE_SPEED || mode == MODE_POSITION) {
        check_for_faults(moved);
    } else {
        s_bad_ticks = 0;
    }

    // 3. Save a sample. No printf here: printing can block.
    if (s_logging) {
        control_sample_t s = {
            .time_us = now, .count = count,
            .setpoint = s_setpoint, .measured = s_measured,
            .output = motor_get_duty(),
        };
        queue_put(&s);
    }

    gpio_put(LOOP_TIMING_PIN, 0);         // timing probe: end
}

// ---- Called from normal code -----------------------------------------------
//
// Each one changes several values, so it pauses interrupts for a moment.
// Otherwise control_tick() could run halfway through and see a mix.

void control_init(void) {
    gpio_init(LOOP_TIMING_PIN);
    gpio_set_dir(LOOP_TIMING_PIN, GPIO_OUT);

    motor_init();
    encoder_init();
    pid_init(&s_speed_pid, SPEED_KP, SPEED_KI, SPEED_KD,
             CONTROL_LOOP_DT_S, 0.0f, 1.0f);
    pid_init(&s_position_pid, POSITION_KP, POSITION_KI, POSITION_KD,
             CONTROL_LOOP_DT_S, -POSITION_MAX_DUTY, POSITION_MAX_DUTY);
}

void control_stop(void) {
    uint32_t irq = save_and_disable_interrupts();
    shut_off();
    s_setpoint = 0.0f;
    restore_interrupts(irq);
}

// Going straight from forward to reverse makes a large current spike.
static bool would_reverse(float request) {
    return request * motor_get_duty() < 0.0f;
}

// The !(a <= b) style in these checks also rejects NaN ("not a number").
control_result_t control_set_duty(float duty) {
    if (!(duty >= -1.0f && duty <= 1.0f)) return CONTROL_BAD_VALUE;
    if (would_reverse(duty)) return CONTROL_MUST_STOP;

    uint32_t irq = save_and_disable_interrupts();
    s_mode = MODE_DUTY;
    s_setpoint = 0.0f;
    motor_enable(true);
    motor_set(duty);
    restore_interrupts(irq);
    return CONTROL_OK;
}

control_result_t control_set_speed(float rpm) {
    if (rpm == 0.0f) { control_stop(); return CONTROL_OK; }   // must always work
    if (ENCODER_COUNTS_PER_REV == 0) return CONTROL_NOT_MEASURED;
    if (!(fabsf(rpm) <= SPEED_LIMIT_RPM)) return CONTROL_BAD_VALUE;
    if (would_reverse(rpm)) return CONTROL_MUST_STOP;

    uint32_t irq = save_and_disable_interrupts();
    // Start fresh from another mode, or when a stopped controller changes direction.
    bool forward = rpm > 0.0f;
    if (s_mode != MODE_SPEED || forward != (s_setpoint > 0.0f)) pid_reset(&s_speed_pid);
    s_speed_pid.out_min = forward ? 0.0f : -1.0f;   // slow down by easing off,
    s_speed_pid.out_max = forward ? 1.0f : 0.0f;    // never by reversing
    s_setpoint = rpm;
    s_mode = MODE_SPEED;
    motor_enable(true);
    restore_interrupts(irq);
    return CONTROL_OK;
}

control_result_t control_set_position(float degrees) {
    if (ENCODER_COUNTS_PER_REV == 0) return CONTROL_NOT_MEASURED;
    if (!(fabsf(degrees) <= POSITION_LIMIT_DEG)) return CONTROL_BAD_VALUE;
    if (s_mode == MODE_DUTY || s_mode == MODE_SPEED) return CONTROL_MUST_STOP;

    uint32_t irq = save_and_disable_interrupts();
    if (s_mode != MODE_POSITION) pid_reset(&s_position_pid);
    s_setpoint = degrees;
    s_mode = MODE_POSITION;
    motor_enable(true);
    restore_interrupts(irq);
    return CONTROL_OK;
}

control_result_t control_zero_position(void) {
    if (s_mode != MODE_OFF) return CONTROL_MUST_STOP;

    uint32_t irq = save_and_disable_interrupts();
    encoder_reset();
    for (int i = 0; i < SPEED_WINDOW; i++) s_history[i] = 0;   // no fake speed spike
    restore_interrupts(irq);
    return CONTROL_OK;
}

control_result_t control_set_gains(float kp, float ki, float kd) {
    if (!(kp >= 0.0f && ki >= 0.0f && kd >= 0.0f)) return CONTROL_BAD_VALUE;

    uint32_t irq = save_and_disable_interrupts();
    pid_set_gains(s_mode == MODE_POSITION ? &s_position_pid : &s_speed_pid, kp, ki, kd);
    restore_interrupts(irq);
    return CONTROL_OK;
}

void control_get_status(control_status_t *out) {
    uint32_t irq = save_and_disable_interrupts();
    const pid_ctrl_t *pid = (s_mode == MODE_POSITION) ? &s_position_pid : &s_speed_pid;
    out->mode = s_mode;
    out->setpoint = s_setpoint;
    out->measured = s_measured;
    out->output = motor_get_duty();
    out->kp = pid->kp;
    out->ki = pid->ki;
    out->kd = pid->kd;
    restore_interrupts(irq);
}

control_fault_t control_take_fault(void) {
    uint32_t irq = save_and_disable_interrupts();
    control_fault_t fault = s_fault;
    s_fault = FAULT_NONE;
    restore_interrupts(irq);
    return fault;
}
