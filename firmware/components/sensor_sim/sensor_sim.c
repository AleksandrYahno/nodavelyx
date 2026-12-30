#include "sensor_sim.h"

#include <stddef.h>

static sensor_status_t sensor_sim_init(sensor_t *sensor)
{
    sensor_sim_t *sim;

    if (sensor == NULL || sensor->ctx == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    sim = (sensor_sim_t *)sensor->ctx;
    sim->next_sequence = 0;
    return SENSOR_OK;
}

static sensor_status_t sensor_sim_read(sensor_t *sensor, sensor_reading_t *out)
{
    sensor_sim_t *sim;
    uint32_t sequence;

    if (sensor == NULL || sensor->ctx == NULL || out == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    sim = (sensor_sim_t *)sensor->ctx;
    sequence = sim->next_sequence;

    out->name = sensor->name;
    out->sequence = sequence;
    out->count = 1;
    out->measurements[0].quantity = SENSOR_QUANTITY_RAW;
    out->measurements[0].value = SENSOR_SIM_VALUE_BASE + (int32_t)(sequence % SENSOR_SIM_VALUE_SPAN);
    sim->next_sequence = sequence + 1;
    return SENSOR_OK;
}

static const sensor_ops_t sensor_sim_ops = {
    .init = sensor_sim_init,
    .read = sensor_sim_read,
};

sensor_status_t sensor_sim_bind(sensor_sim_t *sim, sensor_t *sensor)
{
    if (sim == NULL || sensor == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    if (sensor->ready) {
        return SENSOR_ERR_INVALID_STATE;
    }

    sim->next_sequence = 0;
    sensor->name = SENSOR_SIM_NAME;
    sensor->ops = &sensor_sim_ops;
    sensor->ctx = sim;
    return SENSOR_OK;
}
