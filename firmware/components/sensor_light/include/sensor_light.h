#pragma once

#include <stdint.h>

#include "sensor.h"

/*
 * Digital light sensor driver.
 *
 * sensor_light_bind() validates arguments, stores the GPIO number, and
 * installs the driver operations. It does not touch the pin or write
 * sensor.ready. The sensor object must be zero-initialized.
 * sensor_init() configures the pin as an input with internal pull resistors
 * and interrupts disabled. The driver never drives the pin.
 *
 * Rebinding is allowed while sensor.ready is false, including after a failed
 * initialization. Binding after a successful initialization returns
 * SENSOR_ERR_INVALID_STATE.
 *
 * Each reading holds the raw GPIO level: 0 for LOW and 1 for HIGH. The driver
 * does not interpret the level. Polarity is a board fact applied by the
 * caller. A disconnected or floating input still produces a successful
 * reading.
 *
 * Sequence is a uint32_t counter. After UINT32_MAX it wraps to zero.
 *
 * The bound sensor_light_t and sensor_t must remain valid for the firmware
 * lifetime.
 */

#define SENSOR_LIGHT_NAME "light0"

typedef struct {
    int gpio_num;
    uint32_t next_sequence;
} sensor_light_t;

sensor_status_t sensor_light_bind(sensor_light_t *light, sensor_t *sensor, int gpio_num);
