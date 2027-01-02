#include <setjmp.h>

#include "check.h"
#include "freertos/task.h"
#include "sensor_poll.h"

static void (*g_task)(void *);
static jmp_buf g_done;
static int g_cycles;
static int g_missed;
static BaseType_t g_create = pdPASS;

TickType_t xTaskGetTickCount(void) { return 0; }
unsigned uxTaskGetStackHighWaterMark(void *task)
{
    (void)task;
    return 1024;
}

BaseType_t xTaskDelayUntil(TickType_t *wake, TickType_t period)
{
    (void)wake;
    (void)period;
    if (g_cycles >= 8) {
        longjmp(g_done, 1);
    }
    if (g_cycles == 7 && g_missed == 0) {
        g_missed++;
        return pdFALSE;
    }
    return pdTRUE;
}

BaseType_t xTaskCreate(void (*fn)(void *), const char *name, uint32_t stack, void *arg, unsigned prio, void *handle)
{
    (void)name; (void)stack; (void)arg; (void)prio; (void)handle;
    g_task = fn;
    return g_create;
}

typedef struct {
    int inits;
    int reads;
    int fail_inits;
    sensor_status_t result;
} fake_t;

static sensor_status_t fake_init(sensor_t *s)
{
    fake_t *f = s->ctx;
    return f->inits++ < f->fail_inits ? SENSOR_ERR_INVALID_ARG : SENSOR_OK;
}

static sensor_status_t fake_read(sensor_t *s, sensor_reading_t *out)
{
    fake_t *f = s->ctx;
    f->reads++;
    out->name = s->name;
    out->sequence = (uint32_t)f->reads;
    out->count = 1;
    out->measurements[0] = (sensor_measurement_t){SENSOR_QUANTITY_RAW, f->reads};
    return f->result;
}

static const sensor_ops_t s_ops = {fake_init, fake_read};
static fake_t g_fast, g_slow = {.fail_inits = 1}, g_bad = {.result = SENSOR_ERR_READ_FAILED};
static sensor_state_t g_seen[8][3];

static void on_cycle(const sensor_state_t *states, size_t count, void *ctx)
{
    CHECK(count == 3 && ctx == &g_cycles);
    for (size_t i = 0; i < 3; i++) {
        g_seen[g_cycles][i] = states[i];
    }
    g_cycles++;
    g_fast.result = g_cycles == 3 ? SENSOR_ERR_NOT_READY : SENSOR_OK;
    g_bad.result = g_cycles >= 5 ? SENSOR_OK : SENSOR_ERR_READ_FAILED;
}

int main(void)
{
    sensor_t fast = {.name = "fast", .ops = &s_ops, .ctx = &g_fast};
    sensor_t slow = {.name = "slow", .ops = &s_ops, .ctx = &g_slow};
    sensor_t bad = {.name = "bad", .ops = &s_ops, .ctx = &g_bad};
    sensor_t unbound = {0};
    sensor_poll_config_t cfg[3] = {{&fast, 1000, 0}, {&slow, 2000, 2000}, {&bad, 1000, 0}};
    sensor_poll_config_t invalid[3] = {{&unbound, 1000, 0}, {&fast, 0, 0}, {&fast, 1500, 0}};

    CHECK(sensor_poll_start(NULL, 1, NULL, NULL) == ESP_ERR_INVALID_ARG);
    CHECK(sensor_poll_start(cfg, 0, NULL, NULL) == ESP_ERR_INVALID_ARG);
    CHECK(sensor_poll_start(cfg, SENSOR_POLL_MAX_SENSORS + 1, NULL, NULL) == ESP_ERR_INVALID_ARG);
    for (int i = 0; i < 3; i++) {
        CHECK(sensor_poll_start(&invalid[i], 1, NULL, NULL) == ESP_ERR_INVALID_ARG);
    }

    g_create = pdFALSE;
    CHECK(sensor_poll_start(cfg, 3, on_cycle, &g_cycles) == ESP_ERR_NO_MEM);
    g_create = pdPASS;
    CHECK(sensor_poll_start(cfg, 3, on_cycle, &g_cycles) == ESP_OK);
    CHECK(sensor_poll_start(cfg, 3, on_cycle, &g_cycles) == ESP_ERR_INVALID_STATE);

    if (setjmp(g_done) == 0) {
        g_task(NULL);
    }

    CHECK(g_fast.reads == 8 && g_bad.reads == 8);
    CHECK(g_seen[0][0].polled && g_seen[0][0].status == SENSOR_OK);
    CHECK(g_seen[0][2].polled && g_seen[0][2].status == SENSOR_ERR_READ_FAILED);
    CHECK(g_seen[0][2].consecutive_failures == 1);
    CHECK(g_seen[4][2].status == SENSOR_ERR_READ_FAILED && g_seen[4][2].consecutive_failures == 5);
    /* A later valid reading restores the failed sensor without stopping the others. */
    CHECK(g_seen[5][2].status == SENSOR_OK && g_seen[5][2].consecutive_failures == 0);
    CHECK(g_seen[5][0].status == SENSOR_OK);
    /* A skipped read keeps the previous state. */
    CHECK(g_seen[3][0].status == SENSOR_OK && g_seen[3][0].reading.sequence == 3);
    CHECK(g_seen[3][0].consecutive_failures == 0);
    /* Delayed start, failed init, then retry on the next turn. */
    CHECK(!g_seen[1][1].polled);
    CHECK(g_seen[2][1].polled && g_seen[2][1].status == SENSOR_ERR_INVALID_ARG);
    CHECK(g_seen[4][1].status == SENSOR_OK && g_seen[5][1].reading.sequence == 1);
    CHECK(g_slow.inits == 2 && g_slow.reads == 2);
    CHECK(g_missed == 1);
    return check_result("sensor poller");
}
