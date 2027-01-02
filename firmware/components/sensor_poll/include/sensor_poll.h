#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "sensor.h"

/*
 * Start the single sensor poller task for up to SENSOR_POLL_MAX_SENSORS
 * sensors.
 *
 * The loop runs every SENSOR_POLL_PERIOD_MS. Each sensor is read every
 * period_ms, starting start_delay_ms after the first cycle. Both values must
 * be multiples of SENSOR_POLL_PERIOD_MS.
 *
 * Sensors must be bound and must remain valid for the firmware lifetime. A
 * sensor that is not ready is initialized again at its next turn. A failed
 * read is retried on the sensor's schedule. A successful read restores the
 * published state. A failure of one sensor does not stop the others.
 *
 * If on_cycle is not NULL, it runs in the poller task after every cycle with
 * one state per sensor, in configuration order. It must not block for long.
 *
 * Invalid arguments return ESP_ERR_INVALID_ARG. sensor_poll_start() may be
 * called once. A second sequential call returns ESP_ERR_INVALID_STATE and
 * does not create another task. xTaskCreate failure returns ESP_ERR_NO_MEM.
 *
 * Call sensor_poll_start() from a single startup context. The start path is
 * not thread-safe.
 *
 * If a cycle misses its deadline, xTaskDelayUntil() returns pdFALSE. The
 * poller logs a warning and sets last_wake to the current tick so later
 * delays do not emit a burst of catch-up samples. After that
 * resynchronization, the loop immediately takes one follow-up sample, then
 * waits a full period from the new last_wake.
 *
 * The poller runs until reset. It is not stopped or deleted in normal
 * operation. Sensor objects stay in caller-owned static storage. The task
 * itself is created with xTaskCreate.
 */

#define SENSOR_POLL_PERIOD_MS 1000
#define SENSOR_POLL_MAX_SENSORS 4

typedef struct {
    sensor_t *sensor;
    uint32_t period_ms;
    uint32_t start_delay_ms;
} sensor_poll_config_t;

typedef void (*sensor_poll_cycle_fn)(const sensor_state_t *states, size_t count, void *ctx);

esp_err_t sensor_poll_start(const sensor_poll_config_t *configs, size_t count,
                            sensor_poll_cycle_fn on_cycle, void *ctx);
