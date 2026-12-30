#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sensor.h"
#include "sensor_sim.h"

static int g_failures = 0;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) {                                                                       \
            fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond, __FILE__, __LINE__);         \
            g_failures++;                                                                    \
        }                                                                                    \
    } while (0)

typedef struct {
    int init_calls;
    int read_calls;
    sensor_status_t init_status;
    sensor_status_t read_status;
    int32_t value;
    bool fail_next_read;
} stub_sensor_t;

static sensor_status_t stub_init(sensor_t *sensor)
{
    stub_sensor_t *stub;

    if (sensor == NULL || sensor->ctx == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    stub = (stub_sensor_t *)sensor->ctx;
    stub->init_calls++;
    return stub->init_status;
}

static sensor_status_t stub_read(sensor_t *sensor, sensor_reading_t *out)
{
    stub_sensor_t *stub;

    if (sensor == NULL || sensor->ctx == NULL || out == NULL) {
        return SENSOR_ERR_INVALID_ARG;
    }

    stub = (stub_sensor_t *)sensor->ctx;
    stub->read_calls++;

    out->name = "mutated";
    out->count = 1;
    out->measurements[0].value = 42;
    out->sequence = 99;

    if (stub->fail_next_read) {
        stub->fail_next_read = false;
        return SENSOR_ERR_READ_FAILED;
    }

    out->name = sensor->name;
    out->measurements[0].value = stub->value;
    out->sequence = (uint32_t)stub->read_calls;
    return stub->read_status;
}

static const sensor_ops_t stub_ops = {
    .init = stub_init,
    .read = stub_read,
};

static void bind_stub(sensor_t *sensor, stub_sensor_t *stub)
{
    memset(sensor, 0, sizeof(*sensor));
    memset(stub, 0, sizeof(*stub));
    stub->init_status = SENSOR_OK;
    stub->read_status = SENSOR_OK;
    stub->value = 7;
    sensor->name = "stub";
    sensor->ops = &stub_ops;
    sensor->ctx = stub;
}

static void check_sim_reading(const sensor_reading_t *reading, uint32_t sequence)
{
    CHECK(reading->name != NULL);
    CHECK(strcmp(reading->name, SENSOR_SIM_NAME) == 0);
    CHECK(reading->sequence == sequence);
    CHECK(reading->measurements[0].value == SENSOR_SIM_VALUE_BASE + (int32_t)(sequence % SENSOR_SIM_VALUE_SPAN));
}

static void test_status_names(void)
{
    CHECK(strcmp(sensor_status_name(SENSOR_OK), "SENSOR_OK") == 0);
    CHECK(strcmp(sensor_status_name(SENSOR_ERR_INVALID_ARG), "SENSOR_ERR_INVALID_ARG") == 0);
    CHECK(strcmp(sensor_status_name(SENSOR_ERR_NOT_READY), "SENSOR_ERR_NOT_READY") == 0);
    CHECK(strcmp(sensor_status_name(SENSOR_ERR_INVALID_STATE), "SENSOR_ERR_INVALID_STATE") == 0);
    CHECK(strcmp(sensor_status_name(SENSOR_ERR_READ_FAILED), "SENSOR_ERR_READ_FAILED") == 0);
    CHECK(strcmp(sensor_status_name((sensor_status_t)99), "SENSOR_ERR_UNKNOWN") == 0);
}

static void test_sim_bind_and_sequence(void)
{
    sensor_sim_t sim;
    sensor_t sensor;
    sensor_reading_t reading;
    sensor_status_t status;
    uint32_t i;

    memset(&sim, 0, sizeof(sim));
    memset(&sensor, 0, sizeof(sensor));
    memset(&reading, 0, sizeof(reading));

    CHECK(sensor_sim_bind(NULL, &sensor) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_sim_bind(&sim, NULL) == SENSOR_ERR_INVALID_ARG);

    status = sensor_sim_bind(&sim, &sensor);
    CHECK(status == SENSOR_OK);
    CHECK(sensor.ready == false);
    CHECK(sensor_read(&sensor, &reading) == SENSOR_ERR_NOT_READY);

    CHECK(sensor_init(&sensor) == SENSOR_OK);
    CHECK(sensor.ready == true);
    CHECK(sensor_init(&sensor) == SENSOR_ERR_INVALID_STATE);
    CHECK(sensor_sim_bind(&sim, &sensor) == SENSOR_ERR_INVALID_STATE);

    for (i = 0; i <= 10; i++) {
        status = sensor_read(&sensor, &reading);
        CHECK(status == SENSOR_OK);
        check_sim_reading(&reading, i);
    }

    CHECK(reading.sequence == 10);
    CHECK(reading.measurements[0].value == SENSOR_SIM_VALUE_BASE);
}

static void test_sim_rebind_before_init(void)
{
    sensor_sim_t first;
    sensor_sim_t second;
    sensor_t sensor;
    sensor_reading_t reading;

    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    memset(&sensor, 0, sizeof(sensor));
    memset(&reading, 0, sizeof(reading));

    CHECK(sensor_sim_bind(&first, &sensor) == SENSOR_OK);
    CHECK(sensor.ready == false);
    CHECK(sensor.ctx == &first);

    CHECK(sensor_sim_bind(&second, &sensor) == SENSOR_OK);
    CHECK(sensor.ready == false);
    CHECK(sensor.ctx == &second);

    CHECK(sensor_init(&sensor) == SENSOR_OK);
    CHECK(sensor_read(&sensor, &reading) == SENSOR_OK);
    check_sim_reading(&reading, 0);
    CHECK(first.next_sequence == 0);
    CHECK(second.next_sequence == 1);
}

static void test_sim_sequence_wrap(void)
{
    sensor_sim_t sim;
    sensor_t sensor;
    sensor_reading_t reading;

    memset(&sim, 0, sizeof(sim));
    memset(&sensor, 0, sizeof(sensor));
    memset(&reading, 0, sizeof(reading));

    CHECK(sensor_sim_bind(&sim, &sensor) == SENSOR_OK);
    CHECK(sensor_init(&sensor) == SENSOR_OK);

    sim.next_sequence = UINT32_MAX;
    CHECK(sensor_read(&sensor, &reading) == SENSOR_OK);
    check_sim_reading(&reading, UINT32_MAX);
    CHECK(sim.next_sequence == 0);

    CHECK(sensor_read(&sensor, &reading) == SENSOR_OK);
    check_sim_reading(&reading, 0);
    CHECK(sim.next_sequence == 1);
}

static void test_invalid_arguments_and_missing_ops(void)
{
    sensor_t sensor;
    stub_sensor_t stub;
    sensor_reading_t reading;
    sensor_ops_t missing_init = {
        .init = NULL,
        .read = stub_read,
    };
    sensor_ops_t missing_read = {
        .init = stub_init,
        .read = NULL,
    };

    bind_stub(&sensor, &stub);
    CHECK(sensor_init(NULL) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_read(NULL, &reading) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_read(&sensor, NULL) == SENSOR_ERR_INVALID_ARG);

    sensor.ops = NULL;
    CHECK(sensor_init(&sensor) == SENSOR_ERR_INVALID_ARG);

    bind_stub(&sensor, &stub);
    sensor.name = NULL;
    CHECK(sensor_init(&sensor) == SENSOR_ERR_INVALID_ARG);

    bind_stub(&sensor, &stub);
    sensor.ops = &missing_init;
    CHECK(sensor_init(&sensor) == SENSOR_ERR_INVALID_ARG);

    bind_stub(&sensor, &stub);
    sensor.ops = &missing_read;
    CHECK(sensor_init(&sensor) == SENSOR_ERR_INVALID_ARG);
}

static void test_missing_ops_after_init(void)
{
    sensor_t sensor;
    stub_sensor_t stub;
    sensor_reading_t reading = {
        .name = "original",
        .measurements = {{SENSOR_QUANTITY_RAW, 123}},
        .sequence = 5,
    };
    sensor_ops_t missing_read = {
        .init = stub_init,
        .read = NULL,
    };

    bind_stub(&sensor, &stub);
    CHECK(sensor_init(&sensor) == SENSOR_OK);

    sensor.ops = NULL;
    CHECK(sensor_read(&sensor, &reading) == SENSOR_ERR_INVALID_ARG);
    CHECK(strcmp(reading.name, "original") == 0);
    CHECK(reading.measurements[0].value == 123);
    CHECK(reading.sequence == 5);

    sensor.ops = &missing_read;
    CHECK(sensor_read(&sensor, &reading) == SENSOR_ERR_INVALID_ARG);
    CHECK(strcmp(reading.name, "original") == 0);
    CHECK(reading.measurements[0].value == 123);
    CHECK(reading.sequence == 5);
}

static void test_init_failure_retry_and_read_before_init(void)
{
    sensor_t sensor;
    stub_sensor_t stub;
    sensor_reading_t reading = {
        .name = "original",
        .measurements = {{SENSOR_QUANTITY_RAW, 123}},
        .sequence = 5,
    };

    bind_stub(&sensor, &stub);
    stub.init_status = SENSOR_ERR_READ_FAILED;

    CHECK(sensor_read(&sensor, &reading) == SENSOR_ERR_NOT_READY);
    CHECK(strcmp(reading.name, "original") == 0);
    CHECK(reading.measurements[0].value == 123);
    CHECK(reading.sequence == 5);

    CHECK(sensor_init(&sensor) == SENSOR_ERR_READ_FAILED);
    CHECK(sensor.ready == false);
    CHECK(stub.init_calls == 1);
    CHECK(sensor_read(&sensor, &reading) == SENSOR_ERR_NOT_READY);

    stub.init_status = SENSOR_OK;
    CHECK(sensor_init(&sensor) == SENSOR_OK);
    CHECK(sensor.ready == true);
    CHECK(stub.init_calls == 2);
    CHECK(sensor_read(&sensor, &reading) == SENSOR_OK);
    CHECK(strcmp(reading.name, "stub") == 0);
    CHECK(reading.measurements[0].value == 7);
}

static void test_failed_read_preserves_output_and_recovers(void)
{
    sensor_t sensor;
    stub_sensor_t stub;
    sensor_reading_t reading = {
        .name = "original",
        .measurements = {{SENSOR_QUANTITY_RAW, 123}},
        .sequence = 5,
    };
    sensor_status_t status;

    bind_stub(&sensor, &stub);
    CHECK(sensor_init(&sensor) == SENSOR_OK);

    stub.fail_next_read = true;
    status = sensor_read(&sensor, &reading);
    CHECK(status == SENSOR_ERR_READ_FAILED);
    CHECK(strcmp(reading.name, "original") == 0);
    CHECK(reading.measurements[0].value == 123);
    CHECK(reading.sequence == 5);
    CHECK(stub.read_calls == 1);

    status = sensor_read(&sensor, &reading);
    CHECK(status == SENSOR_OK);
    CHECK(strcmp(reading.name, "stub") == 0);
    CHECK(reading.measurements[0].value == 7);
    CHECK(reading.sequence == 2);
    CHECK(stub.read_calls == 2);
}

int main(void)
{
    test_status_names();
    test_sim_bind_and_sequence();
    test_sim_rebind_before_init();
    test_sim_sequence_wrap();
    test_invalid_arguments_and_missing_ops();
    test_missing_ops_after_init();
    test_init_failure_retry_and_read_before_init();
    test_failed_read_preserves_output_and_recovers();

    if (g_failures != 0) {
        fprintf(stderr, "%d host test check(s) failed\n", g_failures);
        return 1;
    }

    printf("All host sensor tests passed\n");
    return 0;
}
