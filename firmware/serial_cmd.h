// serial_cmd.h - Text commands from the laptop over USB serial.
//
// Protocol (one command per line, '\n' terminated, case-insensitive):
//
//   duty <-1..1>            open-loop duty cycle (Phase 1)
//   speed <rpm>             closed-loop speed setpoint (Phase 3)
//   pos <degrees>           closed-loop position setpoint (Phase 5)
//   zero                    call the current angle 0
//   gains <kp> <ki> <kd>    set gains for the active controller
//   stop                    motor off, controllers reset
//   log <on|off|raw>        start/stop CSV streaming (raw = time_us,count)
//   help                    print this list
//
// Output conventions (tools/log_serial.py relies on these):
//   - When logging starts, print the header once:  time_ms,setpoint,measured,output
//   - Then one data line per sample:               1234,120.0,118.6,0.42
//   - Every other line (status, errors, help) must start with '#'.

#ifndef SERIAL_CMD_H
#define SERIAL_CMD_H

#include <stdbool.h>

#define SERIAL_CMD_MAX_LINE  64
#define SERIAL_CMD_MAX_ARGS  3

typedef enum {
    CMD_NONE = 0,
    CMD_DUTY,
    CMD_SPEED,
    CMD_POS,
    CMD_ZERO,
    CMD_GAINS,
    CMD_STOP,
    CMD_LOG,
    CMD_HELP,
    CMD_UNKNOWN,
} cmd_type_t;

typedef struct {
    cmd_type_t type;
    int        nargs;
    float      args[SERIAL_CMD_MAX_ARGS];  // "log on" -> args[0] = 1, "log off" -> 0, "log raw" -> 2
} serial_cmd_t;

// Reset the line buffer.
void serial_cmd_init(void);

// Non-blocking. Read whatever characters are waiting; when a full line has
// arrived, parse it into *out and return true. Otherwise return false.
// Must NEVER block - it is called from the main loop next to the controller.
bool serial_cmd_poll(serial_cmd_t *out);

// Print the command list (each line starting with '#').
void serial_cmd_print_help(void);

#endif // SERIAL_CMD_H
