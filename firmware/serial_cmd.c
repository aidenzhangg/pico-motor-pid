// serial_cmd.c - Non-blocking line reader + command parser.

#include "serial_cmd.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"

static char s_line[SERIAL_CMD_MAX_LINE];
static int  s_len = 0;
static bool s_too_long = false;

// Every command, and how many numbers must follow it.
static const struct { const char *name; cmd_type_t type; int nargs; } COMMANDS[] = {
    { "duty",  CMD_DUTY,  1 },
    { "speed", CMD_SPEED, 1 },
    { "pos",   CMD_POS,   1 },
    { "zero",  CMD_ZERO,  0 },
    { "gains", CMD_GAINS, 3 },
    { "stop",  CMD_STOP,  0 },
    { "log",   CMD_LOG,   1 },
    { "help",  CMD_HELP,  0 },
};
#define NUM_COMMANDS (sizeof COMMANDS / sizeof COMMANDS[0])

// Start with an empty line.
void serial_cmd_init(void) {
    s_len = 0;
    s_line[0] = '\0';
    s_too_long = false;
}

// Turn one word into a number. "on", "off" and "raw" are for the log command.
static bool parse_arg(cmd_type_t type, const char *word, float *value) {
    if (type == CMD_LOG) {
        if (strcmp(word, "off") == 0) { *value = 0.0f; return true; }
        if (strcmp(word, "on")  == 0) { *value = 1.0f; return true; }
        if (strcmp(word, "raw") == 0) { *value = 2.0f; return true; }
        return false;
    }
    char *end;
    *value = strtof(word, &end);
    return end != word && *end == '\0' && isfinite(*value);
}

// Split the line into words and fill in *out. Anything wrong -> CMD_UNKNOWN.
static void parse_line(char *line, serial_cmd_t *out) {
    out->type = CMD_UNKNOWN;
    out->nargs = 0;

    for (char *c = line; *c; c++) *c = (char)tolower((unsigned char)*c);

    char *word = strtok(line, " \t");
    if (word == NULL) return;

    for (size_t i = 0; i < NUM_COMMANDS; i++) {
        if (strcmp(word, COMMANDS[i].name) != 0) continue;

        int n = 0;
        while ((word = strtok(NULL, " \t")) != NULL) {
            if (n >= COMMANDS[i].nargs) return;                          // too many
            if (!parse_arg(COMMANDS[i].type, word, &out->args[n])) return; // not a number
            n++;
        }
        if (n != COMMANDS[i].nargs) return;                              // too few

        out->nargs = n;
        out->type = COMMANDS[i].type;
        return;
    }
}

// Collect letters until Enter, then parse. Never waits for more letters.
bool serial_cmd_poll(serial_cmd_t *out) {
    int c;
    while ((c = getchar_timeout_us(0)) >= 0) {   // negative = nothing waiting
        if (c == '\n' || c == '\r') {
            if (s_len == 0 && !s_too_long) continue;   // blank line, or \n after \r

            s_line[s_len] = '\0';
            if (s_too_long) {
                out->type = CMD_UNKNOWN;
                out->nargs = 0;
            } else {
                parse_line(s_line, out);
            }
            s_len = 0;
            s_too_long = false;
            return true;
        }
        if (s_len < SERIAL_CMD_MAX_LINE - 1) {
            s_line[s_len++] = (char)c;
        } else {
            s_too_long = true;   // ignore the rest of this line
        }
    }
    return false;
}

void serial_cmd_print_help(void) {
    printf("# duty <-1..1>          open-loop power, e.g. duty 0.5\n");
    printf("# speed <rpm>           hold a speed with PI control\n");
    printf("# pos <degrees>         turn to an angle and hold it\n");
    printf("# zero                  call the current angle 0\n");
    printf("# gains <kp> <ki> <kd>  set gains for the mode in use\n");
    printf("# stop                  motor off\n");
    printf("# log <on|off|raw>      stream CSV (raw = time_us,count)\n");
    printf("# help                  this list\n");
}
