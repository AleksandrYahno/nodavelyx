#include "sensor.h"

#include <stddef.h>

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
