#include "sensor.h"

#include <stddef.h>
#include <stdio.h>

static bool sensor_quantity_valid(sensor_quantity_t quantity)
{
    switch (quantity) {
    case SENSOR_QUANTITY_RAW:
    case SENSOR_QUANTITY_DIGITAL_LEVEL:
    case SENSOR_QUANTITY_TEMPERATURE:
    case SENSOR_QUANTITY_HUMIDITY:
        return true;
    }
    return false;
}

static bool sensor_has_ops(const sensor_t *sensor)
{
    return sensor != NULL &&
           sensor->name != NULL &&
           sensor->ops != NULL &&
           sensor->ops->init != NULL &&
           sensor->ops->read != NULL;
}

sensor_status_t sensor_init(sensor_t *sensor)
{
    sensor_status_t status;

    if (!sensor_has_ops(sensor)) {
        return SENSOR_ERR_INVALID_ARG;
    }

    if (sensor->ready) {
        return SENSOR_ERR_INVALID_STATE;
    }

    status = sensor->ops->init(sensor);
    if (status != SENSOR_OK) {
        sensor->ready = false;
        return status;
    }

    sensor->ready = true;
    return SENSOR_OK;
}

sensor_status_t sensor_read(sensor_t *sensor, sensor_reading_t *out)
{
    sensor_reading_t tmp = {0};
    sensor_status_t status;

    if (!sensor_has_ops(sensor) || out == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    if (!sensor->ready) {
        return SENSOR_ERR_NOT_READY;
    }

    status = sensor->ops->read(sensor, &tmp);
    if (status != SENSOR_OK) {
        return status;
    }

    if (tmp.count == 0 || tmp.count > SENSOR_MAX_MEASUREMENTS) {
        return SENSOR_ERR_READ_FAILED;
    }
    for (size_t i = 0; i < tmp.count; i++) {
        if (!sensor_quantity_valid(tmp.measurements[i].quantity)) {
            return SENSOR_ERR_READ_FAILED;
        }
    }

    *out = tmp;
    return SENSOR_OK;
}

const char *sensor_status_name(sensor_status_t status)
{
    switch (status) {
    case SENSOR_OK:
        return "SENSOR_OK";
    case SENSOR_ERR_INVALID_ARG:
        return "SENSOR_ERR_INVALID_ARG";
    case SENSOR_ERR_NOT_READY:
        return "SENSOR_ERR_NOT_READY";
    case SENSOR_ERR_INVALID_STATE:
        return "SENSOR_ERR_INVALID_STATE";
    case SENSOR_ERR_READ_FAILED:
        return "SENSOR_ERR_READ_FAILED";
    default:
        return "SENSOR_ERR_UNKNOWN";
    }
}

bool sensor_reading_find(const sensor_reading_t *reading, sensor_quantity_t quantity, int32_t *value)
{
    if (reading == NULL || value == NULL || reading->count > SENSOR_MAX_MEASUREMENTS) {
        return false;
    }
    for (size_t i = 0; i < reading->count; i++) {
        if (reading->measurements[i].quantity == quantity) {
            *value = reading->measurements[i].value;
            return true;
        }
    }
    return false;
}

const char *sensor_quantity_name(sensor_quantity_t quantity)
{
    switch (quantity) {
    case SENSOR_QUANTITY_RAW:
        return "value";
    case SENSOR_QUANTITY_DIGITAL_LEVEL:
        return "digital_level";
    case SENSOR_QUANTITY_TEMPERATURE:
        return "temperature";
    case SENSOR_QUANTITY_HUMIDITY:
        return "humidity";
    }
    return "unknown";
}

void sensor_format_value(sensor_quantity_t quantity, int32_t value, char *buf, size_t size)
{
    if (buf == NULL || size == 0) {
        return;
    }
    if (quantity == SENSOR_QUANTITY_TEMPERATURE || quantity == SENSOR_QUANTITY_HUMIDITY) {
        int64_t magnitude = value < 0 ? -(int64_t)value : (int64_t)value;
        snprintf(buf, size, "%s%ld.%ld%s", value < 0 ? "-" : "", (long)(magnitude / 10),
                 (long)(magnitude % 10), quantity == SENSOR_QUANTITY_TEMPERATURE ? "C" : "%");
        return;
    }
    snprintf(buf, size, "%ld", (long)value);
}
