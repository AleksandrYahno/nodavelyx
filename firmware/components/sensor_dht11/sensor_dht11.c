#include "sensor_dht11.h"

#include <stddef.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* The datasheet requires at least 18 ms low. One extra tick covers tick phase. */
#define DHT11_START_LOW_TICKS (pdMS_TO_TICKS(20) + 1)
#define DHT11_EDGE_TIMEOUT_US 150
#define DHT11_BIT_THRESHOLD_US 48
#define DHT11_FRAME_BYTES 5
#define DHT11_RECOVER_AFTER_FAILURES 3
#define DHT11_LOG_EVERY_FAILURES 8

static const char *TAG = "sensor_dht11";
static portMUX_TYPE s_capture_lock = portMUX_INITIALIZER_UNLOCKED;

static bool dht11_gpio_valid(int gpio_num)
{
    return gpio_num >= 0 && gpio_num < 64 && GPIO_IS_VALID_OUTPUT_GPIO(gpio_num);
}

/* Returns how long the line stayed at level, or -1 on timeout. */
static int dht11_pulse_us(gpio_num_t pin, int level)
{
    int64_t start = esp_timer_get_time();

    for (;;) {
        int64_t elapsed = esp_timer_get_time() - start;
        if (gpio_get_level(pin) != level) {
            return (int)elapsed;
        }
        if (elapsed > DHT11_EDGE_TIMEOUT_US) {
            return -1;
        }
    }
}

static const char *dht11_capture(gpio_num_t pin, uint8_t frame[DHT11_FRAME_BYTES])
{
    gpio_set_level(pin, 1);

    if (dht11_pulse_us(pin, 1) < 0) {
        return "no response";
    }
    if (dht11_pulse_us(pin, 0) < 0 || dht11_pulse_us(pin, 1) < 0) {
        return "bad response pulse";
    }

    for (int bit = 0; bit < DHT11_FRAME_BYTES * 8; bit++) {
        int high_us;
        if (dht11_pulse_us(pin, 0) < 0) {
            return "timeout in data";
        }
        high_us = dht11_pulse_us(pin, 1);
        if (high_us < 0) {
            return "timeout in data";
        }
        frame[bit / 8] = (uint8_t)((frame[bit / 8] << 1) | (high_us > DHT11_BIT_THRESHOLD_US ? 1 : 0));
    }
    return NULL;
}

static const char *dht11_decode(const uint8_t frame[DHT11_FRAME_BYTES], int32_t *temperature, int32_t *humidity)
{
    uint8_t sum = (uint8_t)(frame[0] + frame[1] + frame[2] + frame[3]);
    int temp_tenths = frame[3] & 0x7F;
    int32_t t;
    int32_t h;

    if (sum != frame[4]) {
        return "checksum mismatch";
    }
    /* Newer DHT11 revisions report tenths and a sign bit. Older ones send 0. */
    if (frame[1] > 9 || temp_tenths > 9) {
        return "unexpected decimal bytes";
    }

    h = frame[0] * 10 + frame[1];
    t = frame[2] * 10 + temp_tenths;
    if (frame[3] & 0x80) {
        t = -t;
    }
    if (h <= 0 || h > 1000 || t < -200 || t > 800) {
        return "value out of range";
    }

    *temperature = t;
    *humidity = h;
    return NULL;
}

static sensor_status_t dht11_configure_pin(sensor_dht11_t *dht)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << dht->gpio_num,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    /* Release the line before enabling the output driver. */
    if (gpio_set_level((gpio_num_t)dht->gpio_num, 1) != ESP_OK || gpio_config(&config) != ESP_OK) {
        return SENSOR_ERR_INVALID_ARG;
    }
    return SENSOR_OK;
}

static void dht11_release_line(gpio_num_t pin)
{
    (void)gpio_set_level(pin, 1);
}

static sensor_status_t dht11_init(sensor_t *sensor)
{
    sensor_dht11_t *dht;

    if (sensor == NULL || sensor->ctx == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }
    dht = (sensor_dht11_t *)sensor->ctx;
    if (!dht11_gpio_valid(dht->gpio_num)) {
        return SENSOR_ERR_INVALID_ARG;
    }

    if (dht11_configure_pin(dht) != SENSOR_OK) {
        return SENSOR_ERR_INVALID_ARG;
    }

    dht->next_sequence = 0;
    dht->fail_streak = 0;
    dht->earliest_read_us = esp_timer_get_time() + (int64_t)SENSOR_DHT11_POWER_UP_MS * 1000;
    return SENSOR_OK;
}

static sensor_status_t dht11_read(sensor_t *sensor, sensor_reading_t *out)
{
    sensor_dht11_t *dht;
    uint8_t frame[DHT11_FRAME_BYTES] = {0};
    const char *error;
    int32_t temperature = 0;
    int32_t humidity = 0;
    gpio_num_t pin;

    if (sensor == NULL || sensor->ctx == NULL || out == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }
    dht = (sensor_dht11_t *)sensor->ctx;
    if (esp_timer_get_time() < dht->earliest_read_us) {
        return SENSOR_ERR_NOT_READY;
    }
    pin = (gpio_num_t)dht->gpio_num;
    dht11_release_line(pin);

    if (gpio_get_level(pin) == 0) {
        error = "data line stuck low";
    } else {
        gpio_set_level(pin, 0);
        vTaskDelay(DHT11_START_LOW_TICKS);

        portENTER_CRITICAL(&s_capture_lock);
        error = dht11_capture(pin, frame);
        portEXIT_CRITICAL(&s_capture_lock);

        if (error == NULL) {
            error = dht11_decode(frame, &temperature, &humidity);
        }
    }
    dht11_release_line(pin);
    dht->earliest_read_us = esp_timer_get_time() + (int64_t)SENSOR_DHT11_MIN_INTERVAL_MS * 1000;

    if (error != NULL) {
        dht->fail_streak++;
        if (dht->fail_streak >= DHT11_RECOVER_AFTER_FAILURES) {
            (void)dht11_configure_pin(dht);
        }
        if (dht->fail_streak == 1 || (dht->fail_streak % DHT11_LOG_EVERY_FAILURES) == 0) {
            ESP_LOGW(TAG, "GPIO%d: %s (frame %02x %02x %02x %02x %02x)", dht->gpio_num, error,
                     frame[0], frame[1], frame[2], frame[3], frame[4]);
        }
        return SENSOR_ERR_READ_FAILED;
    }

    if (dht->fail_streak > 0) {
        ESP_LOGI(TAG, "GPIO%d: recovered after %lu failed read(s)", dht->gpio_num,
                 (unsigned long)dht->fail_streak);
    }
    dht->fail_streak = 0;
    out->name = sensor->name;
    out->sequence = dht->next_sequence++;
    out->count = 2;
    out->measurements[0] = (sensor_measurement_t){SENSOR_QUANTITY_TEMPERATURE, temperature};
    out->measurements[1] = (sensor_measurement_t){SENSOR_QUANTITY_HUMIDITY, humidity};
    return SENSOR_OK;
}

static const sensor_ops_t s_dht11_ops = {
    .init = dht11_init,
    .read = dht11_read,
};

sensor_status_t sensor_dht11_bind(sensor_dht11_t *dht, sensor_t *sensor, int gpio_num)
{
    if (dht == NULL || sensor == NULL || !dht11_gpio_valid(gpio_num)) {
        return SENSOR_ERR_INVALID_ARG;
    }
    if (sensor->ready) {
        return SENSOR_ERR_INVALID_STATE;
    }

    dht->gpio_num = gpio_num;
    dht->next_sequence = 0;
    dht->fail_streak = 0;
    dht->earliest_read_us = 0;
    sensor->name = SENSOR_DHT11_NAME;
    sensor->ops = &s_dht11_ops;
    sensor->ctx = dht;
    return SENSOR_OK;
}
