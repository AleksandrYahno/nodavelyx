#include <inttypes.h>

#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_err.h"
#include "esp_flash.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "sensor.h"
#include "sensor_poll.h"
#include "sensor_sim.h"

static const char *TAG = "nodavelyx";

static sensor_t s_sensor;
static sensor_sim_t s_sensor_sim;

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

static void start_sensor_polling(void)
{
    sensor_status_t status;
    esp_err_t err;

    status = sensor_sim_bind(&s_sensor_sim, &s_sensor);
    if (status != SENSOR_OK) {
        ESP_LOGE(TAG, "Failed to bind simulated sensor: %s", sensor_status_name(status));
        return;
    }

    status = sensor_init(&s_sensor);
    if (status != SENSOR_OK) {
        ESP_LOGE(TAG, "Failed to initialize sensor: %s", sensor_status_name(status));
        return;
    }

    err = sensor_poll_start(&s_sensor);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start sensor poller: %s", esp_err_to_name(err));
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
    start_sensor_polling();
}
