// main_freertos.c - The same program as main.c, run by FreeRTOS tasks.
// Built only when FREERTOS_KERNEL_PATH is set (see CMakeLists.txt).
//
// The scheduler always runs the highest-priority task that is ready, so the
// control task interrupts all the others exactly when its 1 ms is up.

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "app.h"
#include "control.h"

#define PRIORITY_CONTROL  4   // highest: must be on time
#define PRIORITY_COMMANDS 3
#define PRIORITY_LOGGING  2
#define PRIORITY_DISPLAY  1   // lowest: nobody notices a late redraw

#define STACK_WORDS 1024

// Runs the control loop once per tick (1 ms), measured start to start.
static void control_task(void *arg) {
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    while (true) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(1000 / CONTROL_LOOP_HZ));
        control_tick();
    }
}

// app.c keeps the log state in one place for one user, so commands and logging
// take turns with a mutex. A mutex also lends its holder the waiting task's
// priority, which avoids priority inversion.
static SemaphoreHandle_t s_app_mutex;

// Checks for typed commands 100 times a second.
static void commands_task(void *arg) {
    (void)arg;
    while (true) {
        xSemaphoreTake(s_app_mutex, portMAX_DELAY);
        app_poll_commands();
        xSemaphoreGive(s_app_mutex);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Prints waiting samples. Pausing 5 ms lets the display task run.
static void logging_task(void *arg) {
    (void)arg;
    while (true) {
        xSemaphoreTake(s_app_mutex, portMAX_DELAY);
        app_print_samples();
        xSemaphoreGive(s_app_mutex);
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// The jobs that can wait.
static void display_task(void *arg) {
    (void)arg;
    while (true) {
        app_update_display();
        app_blink_led();
        vTaskDelay(pdMS_TO_TICKS(12));
    }
}

int main(void) {
    app_init();

    s_app_mutex = xSemaphoreCreateMutex();
    configASSERT(s_app_mutex);

    BaseType_t ok = pdPASS;
    ok &= xTaskCreate(control_task,  "control",  STACK_WORDS, NULL, PRIORITY_CONTROL,  NULL);
    ok &= xTaskCreate(commands_task, "commands", STACK_WORDS, NULL, PRIORITY_COMMANDS, NULL);
    ok &= xTaskCreate(logging_task,  "logging",  STACK_WORDS, NULL, PRIORITY_LOGGING,  NULL);
    ok &= xTaskCreate(display_task,  "display",  STACK_WORDS, NULL, PRIORITY_DISPLAY,  NULL);
    configASSERT(ok == pdPASS);

    vTaskStartScheduler();   // never returns
    while (true) { }
}
