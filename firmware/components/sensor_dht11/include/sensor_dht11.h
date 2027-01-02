#pragma once

#include <stdint.h>

#include "sensor.h"

/*
 * DHT11 temperature and humidity driver.
 *
 * sensor_dht11_bind() validates arguments and installs the driver operations.
 * sensor_init() configures the pin as open-drain with the internal pull-up and
 * releases the line. Successful initialization does not prove that a sensor
 * is connected; only a successful read does.
 *
 * A read returns temperature and humidity in tenths of a unit. It blocks the
 * calling task for about 30 ms, of which up to about 6 ms run with interrupts
 * disabled on the current core. Every wait for an edge is bounded.
 *
 * Reads within SENSOR_DHT11_POWER_UP_MS of initialization, or within
 * SENSOR_DHT11_MIN_INTERVAL_MS of the previous attempt, return
 * SENSOR_ERR_NOT_READY without touching the line. Timeouts, checksum errors,
 * and implausible values return SENSOR_ERR_READ_FAILED. A failed read
 * releases the data line. After repeated failures the driver reconfigures
 * the pin and keeps retrying on the normal sampling interval.
 *
 * The bound sensor_dht11_t and sensor_t must remain valid for the firmware
 * lifetime.
 */

#define SENSOR_DHT11_NAME "dht0"
#define SENSOR_DHT11_POWER_UP_MS 1000
#define SENSOR_DHT11_MIN_INTERVAL_MS 1500

typedef struct {
    int gpio_num;
    uint32_t next_sequence;
    uint32_t fail_streak;
    int64_t earliest_read_us;
} sensor_dht11_t;

sensor_status_t sensor_dht11_bind(sensor_dht11_t *dht, sensor_t *sensor, int gpio_num);
