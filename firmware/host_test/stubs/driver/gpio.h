#pragma once

#include <stdint.h>

#include "esp_err.h"

/*
 * Host-only stand-in for the ESP-IDF GPIO driver. By default it declares only
 * the calls an input-only driver needs, so any other GPIO call fails to build.
 * The valid pin mask mirrors the classic ESP32.
 */

typedef enum { GPIO_NUM_0 = 0 } gpio_num_t;
typedef enum {
    GPIO_MODE_DISABLE = 0,
    GPIO_MODE_INPUT = 1,
    GPIO_MODE_OUTPUT = 2,
    GPIO_MODE_INPUT_OUTPUT_OD = 7
} gpio_mode_t;
typedef enum { GPIO_PULLUP_DISABLE = 0, GPIO_PULLUP_ENABLE = 1 } gpio_pullup_t;
typedef enum { GPIO_PULLDOWN_DISABLE = 0, GPIO_PULLDOWN_ENABLE = 1 } gpio_pulldown_t;
typedef enum { GPIO_INTR_DISABLE = 0, GPIO_INTR_ANYEDGE = 3 } gpio_int_type_t;

#define STUB_GPIO_VALID_MASK 0xFFEEFFFFFULL
#define GPIO_IS_VALID_GPIO(gpio_num) ((gpio_num >= 0) && (((1ULL << (gpio_num)) & STUB_GPIO_VALID_MASK) != 0))

typedef struct {
    uint64_t pin_bit_mask;
    gpio_mode_t mode;
    gpio_pullup_t pull_up_en;
    gpio_pulldown_t pull_down_en;
    gpio_int_type_t intr_type;
} gpio_config_t;

esp_err_t gpio_config(const gpio_config_t *config);
int gpio_get_level(gpio_num_t gpio_num);

#ifdef STUB_GPIO_ALLOW_OUTPUT
#define GPIO_IS_VALID_OUTPUT_GPIO(gpio_num) (GPIO_IS_VALID_GPIO(gpio_num) && (gpio_num) < 34)
esp_err_t gpio_set_level(gpio_num_t gpio_num, uint32_t level);
#endif
