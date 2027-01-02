#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Portable sensor API.
 *
 * Operation status is returned by the function. sensor_reading_t holds only
 * successful-read data. A failed read leaves the caller's output unchanged.
 *
 * A successful ops->read() must initialize name, sequence, count, and the
 * first count entries of measurements. The generic API zero-initializes a
 * temporary reading, then copies it to the caller only after SENSOR_OK.
 * A reading with count outside 1..SENSOR_MAX_MEASUREMENTS or an unknown
 * quantity is reported as SENSOR_ERR_READ_FAILED.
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

#define SENSOR_MAX_MEASUREMENTS 4

/* Each quantity fixes the unit and scale of its value. */
typedef enum {
    SENSOR_QUANTITY_RAW = 0,       /* dimensionless */
    SENSOR_QUANTITY_DIGITAL_LEVEL, /* 0 = LOW, 1 = HIGH */
    SENSOR_QUANTITY_TEMPERATURE,   /* tenths of a degree Celsius */
    SENSOR_QUANTITY_HUMIDITY,      /* tenths of a percent relative humidity */
} sensor_quantity_t;

typedef struct {
    sensor_quantity_t quantity;
    int32_t value;
} sensor_measurement_t;

typedef struct {
    const char *name;
    uint32_t sequence;
    size_t count;
    sensor_measurement_t measurements[SENSOR_MAX_MEASUREMENTS];
} sensor_reading_t;

/* Latest outcome for one sensor. reading is meaningful only when status is SENSOR_OK. */
typedef struct {
    const char *name;
    bool polled;
    sensor_status_t status;
    uint32_t consecutive_failures;
    sensor_reading_t reading;
} sensor_state_t;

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

/* Returns the value of the first measurement with this quantity. */
bool sensor_reading_find(const sensor_reading_t *reading, sensor_quantity_t quantity, int32_t *value);

const char *sensor_quantity_name(sensor_quantity_t quantity);

/* Formats a value with its unit, for example "23.5C", "45.0%", or "1". */
void sensor_format_value(sensor_quantity_t quantity, int32_t value, char *buf, size_t size);
