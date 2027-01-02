#include <inttypes.h>

#include "board.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_err.h"
#include "esp_flash.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "oled.h"
#include "screen_task.h"
#include "sensor.h"
#include "sensor_dht11.h"
#include "sensor_light.h"
#include "sensor_poll.h"
#include "wifi_scan.h"

static const char *TAG = "nodavelyx";

static sensor_t s_light;
static sensor_light_t s_light_ctx;
static sensor_t s_dht;
static sensor_dht11_t s_dht_ctx;
static oled_t s_oled;
static sensor_poll_config_t s_poll[2];
static size_t s_poll_count;
static int s_light_index = -1;
static int s_dht_index = -1;

static const status_screen_config_t s_screen = {
    .light_dark_level = BOARD_LIGHT_SENSOR_DARK_LEVEL,
    .show_border = !BOARD_OLED_PROFILE_VERIFIED,
};

static void log_flash_size(void)
{
    uint32_t flash_size = 0;
    esp_err_t err = esp_flash_get_size(NULL, &flash_size);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read flash size: %s", esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "Flash size: %" PRIu32 " bytes", flash_size);
}

/* A NULL states array gives a snapshot with no readings yet. */
static screen_snapshot_t make_snapshot(const sensor_state_t *states)
{
    screen_snapshot_t snapshot = {.has_climate = s_dht_index >= 0, .has_light = s_light_index >= 0};

    if (states != NULL && snapshot.has_climate) {
        snapshot.climate = states[s_dht_index];
    }
    if (states != NULL && snapshot.has_light) {
        snapshot.light = states[s_light_index];
    }
    return snapshot;
}

static void publish_readings(const sensor_state_t *states, size_t count, void *ctx)
{
    (void)count;
    (void)ctx;
    screen_snapshot_t snapshot = make_snapshot(states);
    screen_task_publish(&snapshot);
}

/* Returns the poll index of the sensor, or -1 if binding failed. */
static int add_sensor(sensor_t *sensor, const char *name, int gpio, sensor_status_t bind_status,
                      uint32_t period_ms, uint32_t start_delay_ms)
{
    if (bind_status != SENSOR_OK) {
        ESP_LOGE(TAG, "%s on GPIO%d: bind failed: %s", name, gpio, sensor_status_name(bind_status));
        return -1;
    }

    sensor_status_t status = sensor_init(sensor);
    if (status == SENSOR_OK) {
        ESP_LOGI(TAG, "%s on GPIO%d: initialized", name, gpio);
    } else {
        ESP_LOGE(TAG, "%s on GPIO%d: init failed: %s; will retry", name, gpio, sensor_status_name(status));
    }

    s_poll[s_poll_count] = (sensor_poll_config_t){sensor, period_ms, start_delay_ms};
    return (int)s_poll_count++;
}

static void start_display(void)
{
    const oled_config_t config = {
        .sda_gpio = BOARD_I2C_SDA_GPIO,
        .scl_gpio = BOARD_I2C_SCL_GPIO,
        .controller = BOARD_OLED_IS_SH1106 ? OLED_CONTROLLER_SH1106 : OLED_CONTROLLER_SSD1306,
        .width = BOARD_OLED_WIDTH,
        .height = BOARD_OLED_HEIGHT,
        .profile_verified = BOARD_OLED_PROFILE_VERIFIED,
    };
    esp_err_t err = oled_init(&s_oled, &config);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "OLED: initialized");
    } else {
        ESP_LOGE(TAG, "OLED: init failed: %s; continuing without display", esp_err_to_name(err));
    }
}

static void start_sensor_polling(void)
{
    s_light_index = add_sensor(&s_light, SENSOR_LIGHT_NAME, BOARD_LIGHT_SENSOR_GPIO,
                               sensor_light_bind(&s_light_ctx, &s_light, BOARD_LIGHT_SENSOR_GPIO), 1000, 0);
    s_dht_index = add_sensor(&s_dht, SENSOR_DHT11_NAME, BOARD_DHT11_GPIO,
                             sensor_dht11_bind(&s_dht_ctx, &s_dht, BOARD_DHT11_GPIO), 2000, 2000);

    screen_snapshot_t initial = make_snapshot(NULL);
    esp_err_t err = screen_task_start(&s_oled, &s_screen, &initial);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start display task: %s; continuing without display", esp_err_to_name(err));
    }

    err = sensor_poll_start(s_poll, s_poll_count, publish_readings, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start sensor poller: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "Sensor poller started with %u sensor(s)", (unsigned)s_poll_count);
    }
}

void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    esp_chip_info_t chip_info;

    esp_chip_info(&chip_info);

    unsigned major_revision = chip_info.revision / 100;
    unsigned minor_revision = chip_info.revision % 100;

    ESP_LOGI(TAG, "Application: %s %s", app->project_name, app->version);
    ESP_LOGI(TAG, "ESP-IDF: %s", esp_get_idf_version());
    ESP_LOGI(TAG, "Target: %s", CONFIG_IDF_TARGET);
    ESP_LOGI(TAG, "CPU cores: %u", (unsigned)chip_info.cores);
    ESP_LOGI(TAG, "Silicon revision: %u.%u", major_revision, minor_revision);
    log_flash_size();
    start_display();
    start_sensor_polling();

    esp_err_t err = wifi_scan_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start Wi-Fi scan: %s; continuing without scan", esp_err_to_name(err));
    }
}
