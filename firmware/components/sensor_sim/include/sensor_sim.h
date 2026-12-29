#pragma once

#include <stdint.h>

#include "sensor.h"

/*
 * Deterministic simulated sensor.
 *
 * sensor_sim_bind() validates arguments, stores the context pointer, and
 * installs the simulated operations. It does not initialize the sensor and
 * does not write sensor.ready. The sensor object must be zero-initialized.
 * Call sensor_init() after a successful bind.
 *
 * Rebinding is allowed while sensor.ready is false, including after a failed
 * initialization. Binding after a successful initialization returns
 * SENSOR_ERR_INVALID_STATE.
 *
 * Sequence is a uint32_t counter. After UINT32_MAX it wraps to zero. That
 * wrap is defined unsigned behavior. The simulated value remains
 * 1000 + (sequence % 10), so sequence 9 yields 1009 and sequence 10 yields
 * 1000.
 *
 * The bound sensor_sim_t and sensor_t must remain valid for the firmware
 * lifetime. This implementation does not access hardware.
 */

#define SENSOR_SIM_NAME "sim0"
#define SENSOR_SIM_VALUE_BASE 1000
#define SENSOR_SIM_VALUE_SPAN 10

typedef struct {
    uint32_t next_sequence;
} sensor_sim_t;

sensor_status_t sensor_sim_bind(sensor_sim_t *sim, sensor_t *sensor);
