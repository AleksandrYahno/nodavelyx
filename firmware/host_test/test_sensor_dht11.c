#include <string.h>

#include "board.h"
#include "check.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "sensor_dht11.h"

/* Simulated DHT11 waveform: a list of (level, duration) segments. */
static struct {
    int level;
    int us;
} g_wave[100];
static int g_wave_len;
static int64_t g_now;
static int64_t g_wave_start;
static int64_t g_low_start;
static int64_t g_low_us;
static bool g_driven_low;
static bool g_stuck_low;
static bool g_respond;
static int g_critical;
static int g_critical_entries;
static int g_starts;
static gpio_config_t g_config;
static esp_err_t g_config_result;
static int g_configs;
static sensor_dht11_t g_dht;
static sensor_t g_sensor;

int64_t esp_timer_get_time(void) { return g_now++; }
void vTaskDelay(TickType_t ticks) { g_now += (int64_t)ticks * 10000; }
void stub_enter_critical(void) { g_critical++; g_critical_entries++; }
void stub_exit_critical(void) { g_critical--; }

esp_err_t gpio_config(const gpio_config_t *config)
{
    g_config = *config;
    g_configs++;
    return g_config_result;
}

esp_err_t gpio_set_level(gpio_num_t pin, uint32_t level)
{
    CHECK((int)pin == BOARD_DHT11_GPIO);
    if (level == 0) {
        g_driven_low = true;
        g_low_start = g_now;
        g_starts++;
    } else if (g_driven_low) {
        g_driven_low = false;
        g_low_us = g_now - g_low_start;
        g_wave_start = g_now;
    }
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin)
{
    (void)pin;
    if (g_driven_low || g_stuck_low) {
        return 0;
    }
    if (!g_respond || g_wave_start < 0) {
        return 1;
    }
    int64_t t = g_now - g_wave_start;
    for (int i = 0; i < g_wave_len; i++) {
        if (t < g_wave[i].us) {
            return g_wave[i].level;
        }
        t -= g_wave[i].us;
    }
    return 1;
}

static void seg(int level, int us)
{
    g_wave[g_wave_len].level = level;
    g_wave[g_wave_len].us = us;
    g_wave_len++;
}

static void set_frame(uint8_t h, uint8_t hd, uint8_t t, uint8_t td, uint8_t sum, int bits)
{
    uint8_t f[5] = {h, hd, t, td, sum};
    g_wave_len = 0;
    g_wave_start = -1;
    g_respond = true;
    seg(1, 30);
    seg(0, 80);
    seg(1, 80);
    for (int i = 0; i < bits; i++) {
        seg(0, 50);
        seg(1, (f[i / 8] & (0x80 >> (i % 8))) ? 70 : 27);
    }
    if (bits == 40) {
        seg(0, 50);
    }
}

static void set_good(uint8_t h, uint8_t hd, uint8_t t, uint8_t td)
{
    set_frame(h, hd, t, td, (uint8_t)(h + hd + t + td), 40);
}

static void advance_ms(int ms) { g_now += (int64_t)ms * 1000; }

static void setup(void)
{
    memset(&g_dht, 0, sizeof(g_dht));
    memset(&g_sensor, 0, sizeof(g_sensor));
    g_now = 1000;
    g_wave_start = -1;
    g_driven_low = g_stuck_low = false;
    g_starts = g_critical = g_critical_entries = g_configs = 0;
    g_config_result = ESP_OK;
    set_good(45, 0, 23, 0);
    CHECK(sensor_dht11_bind(&g_dht, &g_sensor, BOARD_DHT11_GPIO) == SENSOR_OK);
    CHECK(sensor_init(&g_sensor) == SENSOR_OK);
    advance_ms(SENSOR_DHT11_POWER_UP_MS);
}

static void expect_values(int32_t temp, int32_t hum, uint32_t seq)
{
    sensor_reading_t r;
    int32_t v = 0;
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_OK);
    CHECK(strcmp(r.name, SENSOR_DHT11_NAME) == 0);
    CHECK(r.sequence == seq);
    CHECK(r.count == 2);
    CHECK(sensor_reading_find(&r, SENSOR_QUANTITY_TEMPERATURE, &v) && v == temp);
    CHECK(sensor_reading_find(&r, SENSOR_QUANTITY_HUMIDITY, &v) && v == hum);
    CHECK(g_critical == 0 && !g_driven_low);
    advance_ms(2000);
}

static void expect_failure(void)
{
    sensor_reading_t r = {.name = "keep", .sequence = 77};
    int64_t before = g_now;
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_ERR_READ_FAILED);
    CHECK(r.sequence == 77 && strcmp(r.name, "keep") == 0);
    CHECK(g_now - before < 50000);
    CHECK(g_critical == 0 && !g_driven_low);
    advance_ms(2000);
}

static void test_bind_and_init(void)
{
    sensor_t s = {0};
    sensor_dht11_t d = {0};
    CHECK(BOARD_DHT11_GPIO == 18);
    CHECK(sensor_dht11_bind(NULL, &s, 18) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_dht11_bind(&d, NULL, 18) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_dht11_bind(&d, &s, 34) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_dht11_bind(&d, &s, 82) == SENSOR_ERR_INVALID_ARG);
    CHECK(sensor_dht11_bind(&d, &s, 18) == SENSOR_OK);
    g_config_result = ESP_ERR_INVALID_ARG;
    CHECK(sensor_init(&s) == SENSOR_ERR_INVALID_ARG);
    CHECK(!s.ready);

    setup();
    CHECK(g_config.pin_bit_mask == (1ULL << 18));
    CHECK(g_config.mode == GPIO_MODE_INPUT_OUTPUT_OD);
    CHECK(g_config.pull_up_en == GPIO_PULLUP_ENABLE);
    CHECK(sensor_dht11_bind(&g_dht, &g_sensor, 18) == SENSOR_ERR_INVALID_STATE);
}

static void test_timing_limits(void)
{
    sensor_reading_t r;
    setup();
    g_sensor.ready = false;
    CHECK(sensor_init(&g_sensor) == SENSOR_OK);
    advance_ms(500);
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_ERR_NOT_READY);
    CHECK(g_starts == 0);
    advance_ms(600);
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_OK);
    CHECK(g_low_us >= 18000);
    CHECK(g_critical_entries == 1);
    advance_ms(1000);
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_ERR_NOT_READY);
    CHECK(g_starts == 1);
    advance_ms(600);
    expect_values(230, 450, 1);
}

static void test_decode(void)
{
    setup();
    expect_values(230, 450, 0);
    set_good(61, 4, 27, 8);
    expect_values(278, 614, 1);
    set_good(50, 0, 5, 0x83);
    expect_values(-53, 500, 2);
}

static void test_failures(void)
{
    setup();
    g_respond = false;
    expect_failure();
    g_stuck_low = true;
    int starts = g_starts;
    expect_failure();
    CHECK(g_starts == starts);
    g_stuck_low = false;
    set_frame(45, 0, 23, 0, 0, 20);
    expect_failure();
    set_frame(45, 0, 23, 0, 1, 40);
    expect_failure();
    set_good(0, 0, 0, 0);
    expect_failure();
    set_good(120, 0, 23, 0);
    expect_failure();
    set_good(45, 0, 90, 0);
    expect_failure();
    set_good(2, 0x5C, 1, 0x0F);
    expect_failure();
    set_good(45, 0, 23, 0);
    expect_values(230, 450, 0);
}

static void test_recovery(void)
{
    sensor_reading_t r;
    int configs;

    setup();
    g_stuck_low = true;
    expect_failure();
    CHECK(g_sensor.ready);
    g_stuck_low = false;
    set_good(45, 0, 23, 0);
    expect_values(230, 450, 0);

    setup();
    g_respond = false;
    expect_failure();
    expect_failure();
    configs = g_configs;
    expect_failure();
    CHECK(g_configs == configs + 1);
    CHECK(g_sensor.ready);
    set_good(61, 4, 27, 8);
    expect_values(278, 614, 0);
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_OK);
    CHECK(r.sequence == 1);
    /* Recovery does not shorten the sampling interval. */
    CHECK(sensor_read(&g_sensor, &r) == SENSOR_ERR_NOT_READY);
}

int main(void)
{
    test_bind_and_init();
    test_timing_limits();
    test_decode();
    test_failures();
    test_recovery();
    return check_result("DHT11");
}
