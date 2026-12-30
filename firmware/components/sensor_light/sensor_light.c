#include "sensor_light.h"

#include <stdbool.h>
#include <stddef.h>

#include "driver/gpio.h"

static bool sensor_light_gpio_valid(int gpio_num)
{
    /* GPIO_IS_VALID_GPIO() shifts by gpio_num, so bound it first. */
    return gpio_num >= 0 && gpio_num < 64 && GPIO_IS_VALID_GPIO(gpio_num);
}

static sensor_status_t sensor_light_init(sensor_t *sensor)
{
    sensor_light_t *light;

    if (sensor == NULL || sensor->ctx == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    light = (sensor_light_t *)sensor->ctx;
    if (!sensor_light_gpio_valid(light->gpio_num)) {
        return SENSOR_ERR_INVALID_ARG;
    }

    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << light->gpio_num,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&config) != ESP_OK) {
        return SENSOR_ERR_INVALID_ARG;
    }

    light->next_sequence = 0;
    return SENSOR_OK;
}

static sensor_status_t sensor_light_read(sensor_t *sensor, sensor_reading_t *out)
{
    sensor_light_t *light;

    if (sensor == NULL || sensor->ctx == NULL || out == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    light = (sensor_light_t *)sensor->ctx;
    out->name = sensor->name;
    out->sequence = light->next_sequence;
    out->count = 1;
    out->measurements[0].quantity = SENSOR_QUANTITY_DIGITAL_LEVEL;
    out->measurements[0].value = (int32_t)gpio_get_level((gpio_num_t)light->gpio_num);
    light->next_sequence++;
    return SENSOR_OK;
}

static const sensor_ops_t sensor_light_ops = {
    .init = sensor_light_init,
    .read = sensor_light_read,
};

sensor_status_t sensor_light_bind(sensor_light_t *light, sensor_t *sensor, int gpio_num)
{
    if (light == NULL || sensor == NULL || !sensor_light_gpio_valid(gpio_num)) {
        return SENSOR_ERR_INVALID_ARG;
    }

    if (sensor->ready) {
        return SENSOR_ERR_INVALID_STATE;
    }

    light->gpio_num = gpio_num;
    light->next_sequence = 0;
    sensor->name = SENSOR_LIGHT_NAME;
    sensor->ops = &sensor_light_ops;
    sensor->ctx = light;
    return SENSOR_OK;
}
