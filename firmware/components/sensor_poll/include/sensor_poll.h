#pragma once

#include "esp_err.h"
#include "sensor.h"

/*
 * Start the single sensor poller task.
 *
 * The sensor object must already be initialized and must remain valid for the
 * firmware lifetime. A NULL or not-ready sensor returns ESP_ERR_INVALID_ARG.
 * sensor_poll_start() may be called once. A second sequential call returns
 * ESP_ERR_INVALID_STATE and does not create another task. xTaskCreate failure
 * returns ESP_ERR_NO_MEM.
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

esp_err_t sensor_poll_start(sensor_t *sensor);
