#pragma once

#include <stdbool.h>
#include <stdint.h>

/*
 * Portable sensor API.
 *
 * Operation status is returned by the function. sensor_reading_t holds only
 * successful-read data. A failed read leaves the caller's output unchanged.
 *
 * A successful ops->read() must initialize every field of sensor_reading_t:
 * name, value, and sequence. The generic API zero-initializes a temporary
 * reading, then copies it to the caller only after SENSOR_OK.
 *
 * sensor_t may be allocated by the caller and must be zero-initialized.
 * Only sensor_init() writes ready. name, ops, and ctx must remain valid for
 * the lifetime of the sensor object. Callers must not write ready.
 */

typedef enum {
    SENSOR_OK = 0,
    SENSOR_ERR_INVALID_ARG,
    SENSOR_ERR_NOT_READY,
    SENSOR_ERR_INVALID_STATE,
    SENSOR_ERR_READ_FAILED,
} sensor_status_t;

typedef struct {
    const char *name;
    int32_t value;
    uint32_t sequence;
} sensor_reading_t;

typedef struct sensor sensor_t;

typedef struct {
    sensor_status_t (*init)(sensor_t *sensor);
    sensor_status_t (*read)(sensor_t *sensor, sensor_reading_t *out);
} sensor_ops_t;

struct sensor {
    const char *name;
    const sensor_ops_t *ops;
    void *ctx;
    bool ready;
};

sensor_status_t sensor_init(sensor_t *sensor);
sensor_status_t sensor_read(sensor_t *sensor, sensor_reading_t *out);
const char *sensor_status_name(sensor_status_t status);
