#pragma once

#if CONFIG_BOARD_JC3248W535 || CONFIG_BOARD_WS35B
#include <stdint.h>
typedef int gpio_num_t;
enum { GPIO_NUM_5 = 5, GPIO_NUM_6, GPIO_NUM_7, GPIO_NUM_15 = 15,
       GPIO_NUM_38 = 38, GPIO_NUM_39, GPIO_NUM_40, GPIO_NUM_41 };
enum { GPIO_MODE_INPUT = 1, GPIO_PULLUP_ENABLE = 1, GPIO_PULLDOWN_DISABLE = 0, GPIO_INTR_DISABLE = 0 };
typedef struct {
    uint64_t pin_bit_mask;
    int mode, pull_up_en, pull_down_en, intr_type;
} gpio_config_t;
int gpio_config(const gpio_config_t* pins);
int gpio_get_level(gpio_num_t pin);
#endif
