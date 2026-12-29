#include "sensor_poll.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SENSOR_POLL_PERIOD_MS 1000
#define SENSOR_POLL_STACK_SIZE 4096
#define SENSOR_POLL_TASK_PRIORITY 5
#define SENSOR_POLL_TASK_NAME "sensor_poll"

static const char *TAG = "sensor_poll";
static bool s_started = false;

static void sensor_poll_task(void *arg)
{
    sensor_t *sensor = (sensor_t *)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period_ticks = pdMS_TO_TICKS(SENSOR_POLL_PERIOD_MS);

    for (;;) {
        sensor_reading_t reading;
        sensor_status_t status = sensor_read(sensor, &reading);

        if (status == SENSOR_OK) {
            ESP_LOGI(TAG, "Sensor %s seq=%lu value=%ld",
                     reading.name,
                     (unsigned long)reading.sequence,
                     (long)reading.value);
        } else {
            ESP_LOGE(TAG, "Sensor read failed: %s", sensor_status_name(status));
        }

        if (xTaskDelayUntil(&last_wake, period_ticks) == pdFALSE) {
            ESP_LOGW(TAG, "Poll deadline missed; resynchronizing without repeated catch-up samples");
            last_wake = xTaskGetTickCount();
        }
    }
}

esp_err_t sensor_poll_start(sensor_t *sensor)
{
    BaseType_t created;

    if (sensor == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!sensor->ready) {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_started) {
        return ESP_ERR_INVALID_STATE;
    }

    created = xTaskCreate(sensor_poll_task,
                          SENSOR_POLL_TASK_NAME,
                          SENSOR_POLL_STACK_SIZE,
                          sensor,
                          SENSOR_POLL_TASK_PRIORITY,
                          NULL);
    if (created != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    return ESP_OK;
}
