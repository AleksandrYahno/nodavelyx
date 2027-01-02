#include "sensor_poll.h"

#include <stdio.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SENSOR_POLL_STACK_SIZE 4096
#define SENSOR_POLL_TASK_PRIORITY 5
#define SENSOR_POLL_TASK_NAME "sensor_poll"

static const char *TAG = "sensor_poll";
static bool s_started = false;

static sensor_t *s_sensors[SENSOR_POLL_MAX_SENSORS];
static uint32_t s_period_cycles[SENSOR_POLL_MAX_SENSORS];
static uint32_t s_wait_cycles[SENSOR_POLL_MAX_SENSORS];
static sensor_state_t s_states[SENSOR_POLL_MAX_SENSORS];
static size_t s_count;
static sensor_poll_cycle_fn s_on_cycle;
static void *s_ctx;

static void log_reading(const sensor_reading_t *reading)
{
    char text[128];
    size_t used = 0;

    text[0] = '\0';
    for (size_t i = 0; i < reading->count && used < sizeof(text); i++) {
        char value[16];
        const sensor_measurement_t *m = &reading->measurements[i];
        sensor_format_value(m->quantity, m->value, value, sizeof(value));
        int n = snprintf(text + used, sizeof(text) - used, " %s=%s", sensor_quantity_name(m->quantity), value);
        if (n < 0) {
            break;
        }
        used += (size_t)n;
    }

    ESP_LOGI(TAG, "Sensor %s seq=%lu%s", reading->name, (unsigned long)reading->sequence, text);
}

static void poll_one(size_t i)
{
    sensor_t *sensor = s_sensors[i];
    sensor_state_t *state = &s_states[i];
    sensor_status_t status = SENSOR_OK;

    if (!sensor->ready) {
        status = sensor_init(sensor);
        if (status == SENSOR_OK) {
            ESP_LOGI(TAG, "Sensor %s initialized on retry", state->name);
        }
    }

    if (status == SENSOR_OK) {
        status = sensor_read(sensor, &state->reading);
        if (status == SENSOR_OK) {
            if (state->consecutive_failures > 0) {
                ESP_LOGI(TAG, "Sensor %s recovered after %lu failure(s)", state->name,
                         (unsigned long)state->consecutive_failures);
            }
            state->consecutive_failures = 0;
            log_reading(&state->reading);
        } else if (status == SENSOR_ERR_NOT_READY) {
            /* The driver is enforcing its sampling interval. Keep the last state. */
            return;
        }
    }

    if (status != SENSOR_OK) {
        state->consecutive_failures++;
        if (state->consecutive_failures == 1 || (state->consecutive_failures % 8) == 0) {
            ESP_LOGE(TAG, "Sensor %s failed: %s", state->name, sensor_status_name(status));
        }
    }

    state->polled = true;
    state->status = status;
}

static void sensor_poll_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period_ticks = pdMS_TO_TICKS(SENSOR_POLL_PERIOD_MS);

    bool logged_stack = false;

    (void)arg;
    for (;;) {
        for (size_t i = 0; i < s_count; i++) {
            if (s_wait_cycles[i] > 0) {
                s_wait_cycles[i]--;
                continue;
            }
            poll_one(i);
            s_wait_cycles[i] = s_period_cycles[i] - 1;
        }

        if (s_on_cycle != NULL) {
            s_on_cycle(s_states, s_count, s_ctx);
        }
        if (!logged_stack) {
            logged_stack = true;
            ESP_LOGI(TAG, "Sensor poller stack high-water mark: %u bytes",
                     (unsigned)uxTaskGetStackHighWaterMark(NULL));
        }

        if (xTaskDelayUntil(&last_wake, period_ticks) == pdFALSE) {
            ESP_LOGW(TAG, "Poll deadline missed; resynchronizing without repeated catch-up samples");
            last_wake = xTaskGetTickCount();
        }
    }
}

esp_err_t sensor_poll_start(const sensor_poll_config_t *configs, size_t count,
                            sensor_poll_cycle_fn on_cycle, void *ctx)
{
    BaseType_t created;

    if (configs == NULL || count == 0 || count > SENSOR_POLL_MAX_SENSORS) {
        return ESP_ERR_INVALID_ARG;
    }
    for (size_t i = 0; i < count; i++) {
        const sensor_poll_config_t *c = &configs[i];
        if (c->sensor == NULL || c->sensor->name == NULL || c->sensor->ops == NULL ||
            c->period_ms == 0 || c->period_ms % SENSOR_POLL_PERIOD_MS != 0 ||
            c->start_delay_ms % SENSOR_POLL_PERIOD_MS != 0) {
            return ESP_ERR_INVALID_ARG;
        }
    }

    if (s_started) {
        return ESP_ERR_INVALID_STATE;
    }

    for (size_t i = 0; i < count; i++) {
        s_sensors[i] = configs[i].sensor;
        s_period_cycles[i] = configs[i].period_ms / SENSOR_POLL_PERIOD_MS;
        s_wait_cycles[i] = configs[i].start_delay_ms / SENSOR_POLL_PERIOD_MS;
        s_states[i] = (sensor_state_t){.name = configs[i].sensor->name, .status = SENSOR_ERR_NOT_READY};
    }
    s_count = count;
    s_on_cycle = on_cycle;
    s_ctx = ctx;

    created = xTaskCreate(sensor_poll_task,
                          SENSOR_POLL_TASK_NAME,
                          SENSOR_POLL_STACK_SIZE,
                          NULL,
                          SENSOR_POLL_TASK_PRIORITY,
                          NULL);
    if (created != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    return ESP_OK;
}
