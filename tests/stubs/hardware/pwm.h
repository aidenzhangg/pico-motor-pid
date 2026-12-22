#ifndef STUB_PWM_H
#define STUB_PWM_H
#include "pico/stdlib.h"
static inline uint pwm_gpio_to_slice_num(uint pin) { (void)pin; return 0; }
static inline void pwm_set_wrap(uint slice, uint16_t wrap) { (void)slice; stub_pwm_wrap = wrap; }
static inline void pwm_set_clkdiv(uint slice, float divider) { (void)slice; (void)divider; }
static inline void pwm_set_enabled(uint slice, bool on) { (void)slice; (void)on; }
static inline void pwm_set_gpio_level(uint pin, uint16_t level) { (void)pin; stub_pwm_level = level; }
#endif
