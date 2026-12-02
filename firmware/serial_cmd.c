// serial_cmd.c - Non-blocking line reader + command parser. See serial_cmd.h.

#include "serial_cmd.h"

#include <stdio.h>
#include "pico/stdlib.h"

static char s_line[SERIAL_CMD_MAX_LINE];
static int  s_len = 0;

void serial_cmd_init(void) {
    s_len = 0;
    s_line[0] = '\0';
}

bool serial_cmd_poll(serial_cmd_t *out) {
    // TODO(aiden): 1. Loop on getchar_timeout_us(0) until it returns
    //                 PICO_ERROR_TIMEOUT (no more characters waiting).
    // TODO(aiden): 2. Append to s_line; on '\n' or '\r' terminate the string and parse.
    //                 Handle overflow (line longer than SERIAL_CMD_MAX_LINE) safely.
    // TODO(aiden): 3. Parse: first word -> cmd_type_t, then up to
    //                 SERIAL_CMD_MAX_ARGS floats (strtof / sscanf). Unknown words
    //                 -> CMD_UNKNOWN so main can print "# unknown command".
    // TODO(aiden): 4. Return true only when *out holds a complete command.
    (void)out;
    (void)s_line;
    (void)s_len;
    return false;
}

void serial_cmd_print_help(void) {
    // TODO(aiden): Print the command list from serial_cmd.h, each line prefixed with '#'.
}
