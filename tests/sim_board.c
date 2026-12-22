// sim_board.c - The real firmware on a SIMULATED motor, talking over a pipe.
// tools/run_hil_suite.py --sim uses it in place of a USB serial port.
//
// "@run 100" lets 100 ms pass, then prints "@done". Any other line is passed
// to the firmware as if it had been typed.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "plant.h"

int main(void) {
    static char typed[1024];
    char line[256];

    app_init();
    while (fgets(line, sizeof line, stdin)) {
        if (strncmp(line, "@run ", 5) != 0) {
            if (strlen(typed) + strlen(line) < sizeof typed) strcat(typed, line);
            continue;
        }
        stub_typed = typed;
        for (int ms = atoi(line + 5); ms > 0; ms--) {
            app_poll_commands();
            run_ms(1);
            app_print_samples();
        }
        typed[0] = '\0';
        puts("@done");
        fflush(stdout);
    }
    return 0;
}
