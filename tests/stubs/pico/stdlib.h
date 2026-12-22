// Fake Pico SDK for tests on a computer. Each test defines the variables and
// functions marked "extern" that it needs.
#ifndef STUB_PICO_STDLIB_H
#define STUB_PICO_STDLIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef unsigned int uint;

#define GPIO_OUT 1
#define GPIO_IN  0
#define GPIO_FUNC_PWM 4
#define GPIO_FUNC_SPI 1
#define PICO_DEFAULT_LED_PIN 25
#define GPIO_IRQ_EDGE_FALL 4u
#define GPIO_IRQ_EDGE_RISE 8u

typedef void (*gpio_irq_callback_t)(uint gpio, uint32_t events);

extern uint32_t            stub_pins;        // one bit per GPIO
extern uint32_t            stub_time_us;
extern int                 stub_pwm_level, stub_pwm_wrap;
extern gpio_irq_callback_t stub_gpio_callback;
extern const char         *stub_typed;       // characters waiting on "USB"

static inline void gpio_init(uint pin) { (void)pin; }
static inline void gpio_set_dir(uint pin, bool out) { (void)pin; (void)out; }
static inline void gpio_pull_up(uint pin) { (void)pin; }
static inline void gpio_set_function(uint pin, int function) { (void)pin; (void)function; }
static inline void gpio_put(uint pin, bool on) {
    if (on) stub_pins |= 1u << pin; else stub_pins &= ~(1u << pin);
}
static inline bool gpio_get(uint pin) { return (stub_pins >> pin) & 1u; }
static inline uint32_t gpio_get_all(void) { return stub_pins; }
static inline void gpio_set_irq_enabled_with_callback(uint pin, uint32_t events, bool on, gpio_irq_callback_t cb) {
    (void)pin; (void)events; (void)on; stub_gpio_callback = cb;
}
static inline void gpio_set_irq_enabled(uint pin, uint32_t events, bool on) {
    (void)pin; (void)events; (void)on;
}
static inline int getchar_timeout_us(uint32_t us) {
    (void)us;
    return (stub_typed && *stub_typed) ? (unsigned char)*stub_typed++ : -1;
}
// Every look at the clock moves it on, so timeouts end.
static inline uint32_t time_us_32(void) { return stub_time_us++; }
static inline uint32_t get_absolute_time(void) { return stub_time_us; }
static inline uint32_t to_ms_since_boot(uint32_t t) { return t / 1000; }
static inline void stdio_init_all(void) { }
static inline void sleep_ms(uint32_t ms) { stub_time_us += ms * 1000; }

#endif
