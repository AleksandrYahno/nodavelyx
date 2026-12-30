#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "driver/gpio.h"
#include "sensor.h"
#include "sensor_light.h"

static int g_failures = 0;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) {                                                                       \
            fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond, __FILE__, __LINE__);         \
            g_failures++;                                                                    \
        }                                                                                    \
    } while (0)

static struct {
    int config_calls;
    int read_calls;
    esp_err_t config_result;
    gpio_config_t config;
    int read_pin;
    int level;
} g_gpio;

static sensor_light_t g_light;
static sensor_t g_sensor;

esp_err_t gpio_config(const gpio_config_t *config)
{
    g_gpio.config_calls++;
    g_gpio.config = *config;
    return g_gpio.config_result;
}

int gpio_get_level(gpio_num_t gpio_num)
{
    g_gpio.read_calls++;
    g_gpio.read_pin = (int)gpio_num;
    return g_gpio.level;
}

static void reset_fixture(void)
{
    memset(&g_gpio, 0, sizeof(g_gpio));
    memset(&g_light, 0, sizeof(g_light));
    memset(&g_sensor, 0, sizeof(g_sensor));
    g_gpio.config_result = ESP_OK;
    g_gpio.read_pin = -1;
    /* Seed non-default values so omitted settings are caught. */
    g_gpio.config.mode = GPIO_MODE_OUTPUT;
    g_gpio.config.pull_up_en = GPIO_PULLUP_ENABLE;
    g_gpio.config.pull_down_en = GPIO_PULLDOWN_ENABLE;
    g_gpio.config.intr_type = GPIO_INTR_ANYEDGE;
}

static void start_fixture(void)
{
    reset_fixture();
    CHECK(sensor_light_bind(&g_light, &g_sensor, BOARD_LIGHT_SENSOR_GPIO) == SENSOR_OK);
    CHECK(sensor_init(&g_sensor) == SENSOR_OK);
}

static void check_reading(int level, uint32_t sequence)
{
    sensor_reading_t reading = { .name = "unset", .measurements = {{SENSOR_QUANTITY_RAW, -1}}, .sequence = sequence + 7 };

    g_gpio.level = level;
    CHECK(sensor_read(&g_sensor, &reading) == SENSOR_OK);
    CHECK(reading.name != NULL && strcmp(reading.name, SENSOR_LIGHT_NAME) == 0);
    CHECK(reading.count == 1);
    CHECK(reading.measurements[0].quantity == SENSOR_QUANTITY_DIGITAL_LEVEL);
    CHECK(reading.measurements[0].value == level);
    CHECK(reading.sequence == sequence);
    CHECK(g_gpio.read_pin == BOARD_LIGHT_SENSOR_GPIO);
}

static void test_board_pin(void)
{
    CHECK(BOARD_LIGHT_SENSOR_GPIO == 19);
}

static void test_invalid_bind(void)
{
    reset_fixture();
    CHECK(sensor_light_bind(NULL, &g_sensor, 19) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_light_bind(&g_light, NULL, 19) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_light_bind(&g_light, &g_sensor, -1) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_light_bind(&g_light, &g_sensor, 20) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_light_bind(&g_light, &g_sensor, 40) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_light_bind(&g_light, &g_sensor, 64 + 19) == SENSOR_ERR_INVALID_ARG);
    CHECK(g_sensor.ops == NULL);
    CHECK(g_sensor.ctx == NULL);
    CHECK(g_gpio.config_calls == 0);
}

static void test_bind_does_not_touch_gpio(void)
{
    sensor_reading_t reading;

    reset_fixture();
    CHECK(sensor_light_bind(&g_light, &g_sensor, 18) == SENSOR_OK);
    CHECK(sensor_light_bind(&g_light, &g_sensor, BOARD_LIGHT_SENSOR_GPIO) == SENSOR_OK);
    CHECK(g_light.gpio_num == BOARD_LIGHT_SENSOR_GPIO);
    CHECK(g_sensor.ready == false);
    CHECK(sensor_read(&g_sensor, &reading) == SENSOR_ERR_NOT_READY);
    CHECK(g_gpio.config_calls == 0);
    CHECK(g_gpio.read_calls == 0);
}

static void test_init_configures_input_only(void)
{
    start_fixture();
    CHECK(g_gpio.config_calls == 1);
    CHECK(g_gpio.config.pin_bit_mask == (1ULL << BOARD_LIGHT_SENSOR_GPIO));
    CHECK(g_gpio.config.mode == GPIO_MODE_INPUT);
    CHECK(g_gpio.config.pull_up_en == GPIO_PULLUP_DISABLE);
    CHECK(g_gpio.config.pull_down_en == GPIO_PULLDOWN_DISABLE);
    CHECK(g_gpio.config.intr_type == GPIO_INTR_DISABLE);

    CHECK(sensor_init(&g_sensor) == SENSOR_ERR_INVALID_STATE);
    CHECK(sensor_light_bind(&g_light, &g_sensor, 18) == SENSOR_ERR_INVALID_STATE);
    CHECK(g_light.gpio_num == BOARD_LIGHT_SENSOR_GPIO);
    CHECK(g_gpio.config_calls == 1);
}

static void test_init_failure_and_retry(void)
{
    sensor_reading_t reading;

    reset_fixture();
    g_gpio.config_result = ESP_ERR_INVALID_ARG;
    CHECK(sensor_light_bind(&g_light, &g_sensor, BOARD_LIGHT_SENSOR_GPIO) == SENSOR_OK);
    CHECK(sensor_init(&g_sensor) == SENSOR_ERR_INVALID_ARG);
    CHECK(g_sensor.ready == false);
    CHECK(sensor_read(&g_sensor, &reading) == SENSOR_ERR_NOT_READY);
    CHECK(g_gpio.read_calls == 0);

    g_gpio.config_result = ESP_OK;
    CHECK(sensor_init(&g_sensor) == SENSOR_OK);
    CHECK(g_sensor.ready == true);
    CHECK(g_gpio.config_calls == 2);
    check_reading(1, 0);
}

static void test_raw_levels_and_sequence(void)
{
    start_fixture();
    check_reading(0, 0);
    check_reading(1, 1);
    check_reading(1, 2);
    check_reading(0, 3);
    CHECK(g_gpio.read_calls == 4);
    CHECK(g_gpio.config_calls == 1);

    g_light.next_sequence = UINT32_MAX;
    check_reading(1, UINT32_MAX);
    check_reading(0, 0);
}

static void test_driver_ops_reject_missing_context(void)
{
    sensor_reading_t reading = { .name = "original", .measurements = {{SENSOR_QUANTITY_RAW, 123}}, .sequence = 5 };

    start_fixture();
    CHECK(g_sensor.ops->read(&g_sensor, NULL) == SENSOR_ERR_INVALID_ARG);
    g_sensor.ctx = NULL;
    CHECK(g_sensor.ops->init(&g_sensor) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_read(&g_sensor, &reading) == SENSOR_ERR_INVALID_ARG);
    CHECK(strcmp(reading.name, "original") == 0);
    CHECK(reading.measurements[0].value == 123);
    CHECK(reading.sequence == 5);
    CHECK(g_gpio.read_calls == 0);
}

int main(void)
{
    test_board_pin();
    test_invalid_bind();
    test_bind_does_not_touch_gpio();
    test_init_configures_input_only();
    test_init_failure_and_retry();
    test_raw_levels_and_sequence();
    test_driver_ops_reject_missing_context();

    if (g_failures != 0) {
        fprintf(stderr, "%d host test check(s) failed\n", g_failures);
        return 1;
    }

    printf("All host light sensor tests passed\n");
    return 0;
}
