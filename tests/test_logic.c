// test_logic.c - Encoder transitions, PID limits and command parsing.
#include "check.h"
#include "pid.h"
#include "quadrature.h"
#include "serial_cmd.h"
#include "pico/stdlib.h"

uint32_t stub_pins, stub_time_us;
int stub_pwm_level, stub_pwm_wrap;
gpio_irq_callback_t stub_gpio_callback;
const char *stub_typed;

static void test_encoder_transitions(void) {
    const uint8_t forward[4] = { 0, 2, 3, 1 };   // the order of states going forward
    for (int i = 0; i < 4; i++) {
        uint8_t here = forward[i], next = forward[(i + 1) % 4], opposite = forward[(i + 2) % 4];
        CHECK(quadrature_step(here, next) == 1);
        CHECK(quadrature_step(next, here) == -1);
        CHECK(quadrature_step(here, here) == 0);
        CHECK(quadrature_step(here, opposite) == QUAD_INVALID);
    }
}

static void test_pid_saturation(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 1.0f, 0.0f, 0.0f, 0.001f, -1.0f, 1.0f);
    CHECK_NEAR(pid_update(&pid, 0.5f, 0.0f), 0.5, 1e-6);
    CHECK(pid_update(&pid, 1000.0f, 0.0f) == 1.0f);
    CHECK(pid_update(&pid, -1000.0f, 0.0f) == -1.0f);
}

static void test_pid_integral(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 0.0f, 2.0f, 0.0f, 0.001f, -1.0f, 1.0f);
    float out = 0.0f;
    for (int i = 0; i < 100; i++) out = pid_update(&pid, 1.0f, 0.0f);
    CHECK_NEAR(out, 0.2, 1e-4);              // 2 x error 1 x 0.1 s
}

static void test_pid_anti_windup(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 0.0f, 10.0f, 0.0f, 0.001f, -1.0f, 1.0f);
    for (int i = 0; i < 10000; i++) pid_update(&pid, 100.0f, 0.0f);   // stuck at the limit
    CHECK(pid.integrator <= 1.0f);           // without anti-windup this would be 10000
    CHECK(pid_update(&pid, 0.0f, 100.0f) < 1.0f);   // and it lets go at once

    for (int i = 0; i < 10000; i++) pid_update(&pid, -100.0f, 0.0f);
    CHECK(pid.integrator >= -1.0f);
}

static void test_pid_derivative(void) {
    pid_ctrl_t pid;
    pid_init(&pid, 0.0f, 0.0f, 0.01f, 0.001f, -1.0f, 1.0f);
    CHECK(pid_update(&pid, 0.0f, 50.0f) == 0.0f);     // first call: no history, no kick
    CHECK(pid_update(&pid, 500.0f, 50.0f) == 0.0f);   // new target: no kick
    CHECK(pid_update(&pid, 500.0f, 50.1f) < 0.0f);    // rising: pushes back
}

static cmd_type_t type_in(const char *text, serial_cmd_t *cmd) {
    stub_typed = text;
    cmd->type = CMD_NONE;
    serial_cmd_poll(cmd);
    return cmd->type;
}

static void test_commands(void) {
    serial_cmd_t c;
    serial_cmd_init();
    CHECK(type_in("Duty 0.5\r\n", &c) == CMD_DUTY && c.args[0] == 0.5f);
    CHECK(type_in("speed -120\n", &c) == CMD_SPEED && c.args[0] == -120.0f);
    CHECK(type_in("gains 1 2 3\n", &c) == CMD_GAINS && c.args[2] == 3.0f);
    CHECK(type_in("log on\n", &c) == CMD_LOG && c.args[0] == 1.0f);
    CHECK(type_in("log raw\n", &c) == CMD_LOG && c.args[0] == 2.0f);

    CHECK(type_in("sto", &c) == CMD_NONE);            // half a line: keep waiting
    CHECK(type_in("p\n", &c) == CMD_STOP);

    const char *bad[] = { "banana\n", "duty\n", "duty x\n", "duty 1x\n", "duty nan\n",
                          "gains 1 2\n", "stop 1\n", "log maybe\n" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(type_in(bad[i], &c) == CMD_UNKNOWN);
    }

    char longline[202];
    for (int i = 0; i < 200; i++) longline[i] = 'a';
    longline[200] = '\n'; longline[201] = '\0';
    CHECK(type_in(longline, &c) == CMD_UNKNOWN);      // too long: ignored safely
    CHECK(type_in("stop\n", &c) == CMD_STOP);         // and the next line still works
}

// Throw random bytes at the parser. It must never accept a command with a
// number that isn't finite, and must always recover.
static void test_random_input(void) {
    static const char words[] = "duty speed gains log on raw stop 0123456789.-e+naif\t \r\n\n\n";
    char text[400];
    uint32_t seed = 1;
    serial_cmd_t c;
    int bad = 0;
    for (int round = 0; round < 5000; round++) {
        for (size_t i = 0; i + 1 < sizeof text; i++) {
            seed = seed * 1103515245u + 12345u;
            uint32_t r = seed >> 16;
            char ch = (round % 2) ? words[r % (sizeof words - 1)] : (char)(1 + r % 255);
            text[i] = ch;
        }
        text[sizeof text - 1] = '\0';
        stub_typed = text;
        while (serial_cmd_poll(&c)) {
            if (c.nargs < 0 || c.nargs > SERIAL_CMD_MAX_ARGS) bad++;
            for (int i = 0; i < c.nargs && i < SERIAL_CMD_MAX_ARGS; i++) {
                if (!isfinite(c.args[i])) bad++;
            }
        }
    }
    CHECK(bad == 0);
    type_in("\n", &c);
    CHECK(type_in("stop\n", &c) == CMD_STOP);
}

int main(void) {
    test_encoder_transitions();
    test_pid_saturation();
    test_pid_integral();
    test_pid_anti_windup();
    test_pid_derivative();
    test_commands();
    test_random_input();
    return CHECK_REPORT();
}
