#include "wifi_scan.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "wifi_discovery.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#define WIFI_SCAN_TASK_STACK_SIZE 8192
/* Below the display task so discovery never delays sampling or rendering. */
#define WIFI_SCAN_TASK_PRIORITY 3
#define WIFI_SCAN_TASK_NAME "wifi_scan"
#define WIFI_SCAN_MAX_LOGGED_APS 32
#define WIFI_SCAN_STA_START_TIMEOUT_MS 5000
#define WIFI_SCAN_DONE_TIMEOUT_MS 20000
#define WIFI_SCAN_SSID_MAX_LEN 32

#define WIFI_SCAN_STA_STARTED_BIT BIT0
#define WIFI_SCAN_DONE_BIT BIT1

static const char *TAG = "wifi_scan";

static bool s_started = false;
static EventGroupHandle_t s_events;
static uint32_t s_scan_status;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static wifi_discovery_snapshot_t s_snapshot;

static void publish_state(wifi_discovery_state_t state, wifi_discovery_error_t error)
{
    portENTER_CRITICAL(&s_lock);
    s_snapshot.state = state;
    s_snapshot.error = error;
    portEXIT_CRITICAL(&s_lock);
}

static void publish_results(const wifi_discovery_snapshot_t *snapshot)
{
    portENTER_CRITICAL(&s_lock);
    s_snapshot = *snapshot;
    portEXIT_CRITICAL(&s_lock);
}

void wifi_scan_get_snapshot(wifi_discovery_snapshot_t *out)
{
    if (out == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_lock);
    *out = s_snapshot;
    portEXIT_CRITICAL(&s_lock);
}

static void log_heap(const char *when)
{
    ESP_LOGI(TAG, "Free heap %s: %" PRIu32 " bytes; minimum free heap: %" PRIu32 " bytes", when,
             esp_get_free_heap_size(), esp_get_minimum_free_heap_size());
}

static const char *auth_mode_name(wifi_auth_mode_t authmode)
{
    switch (authmode) {
    case WIFI_AUTH_OPEN:
        return "OPEN";
    case WIFI_AUTH_WEP:
        return "WEP";
    case WIFI_AUTH_WPA_PSK:
        return "WPA_PSK";
    case WIFI_AUTH_WPA2_PSK:
        return "WPA2_PSK";
    case WIFI_AUTH_WPA_WPA2_PSK:
        return "WPA_WPA2_PSK";
    case WIFI_AUTH_ENTERPRISE:
        return "WPA2_ENTERPRISE";
    case WIFI_AUTH_WPA3_PSK:
        return "WPA3_PSK";
    case WIFI_AUTH_WPA2_WPA3_PSK:
        return "WPA2_WPA3_PSK";
    case WIFI_AUTH_WAPI_PSK:
        return "WAPI_PSK";
    case WIFI_AUTH_OWE:
        return "OWE";
    case WIFI_AUTH_WPA3_ENT_192:
        return "WPA3_ENT_192";
    case WIFI_AUTH_DPP:
        return "DPP";
    case WIFI_AUTH_WPA3_ENTERPRISE:
        return "WPA3_ENTERPRISE";
    case WIFI_AUTH_WPA2_WPA3_ENTERPRISE:
        return "WPA2_WPA3_ENTERPRISE";
    case WIFI_AUTH_WPA_ENTERPRISE:
        return "WPA_ENTERPRISE";
    default:
        return "UNKNOWN";
    }
}

static void copy_ssid(char out[WIFI_SCAN_SSID_MAX_LEN + 1], const uint8_t ssid[33])
{
    memcpy(out, ssid, WIFI_SCAN_SSID_MAX_LEN);
    out[WIFI_SCAN_SSID_MAX_LEN] = '\0';
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base != WIFI_EVENT || s_events == NULL) {
        return;
    }

    if (event_id == WIFI_EVENT_STA_START) {
        xEventGroupSetBits(s_events, WIFI_SCAN_STA_STARTED_BIT);
        return;
    }

    if (event_id == WIFI_EVENT_SCAN_DONE) {
        const wifi_event_sta_scan_done_t *done = (const wifi_event_sta_scan_done_t *)event_data;
        s_scan_status = (done != NULL) ? done->status : 1;
        xEventGroupSetBits(s_events, WIFI_SCAN_DONE_BIT);
    }
}

static void release_scan_results(void)
{
    esp_err_t err = esp_wifi_clear_ap_list();
    if (err != ESP_OK && err != ESP_ERR_WIFI_NOT_INIT && err != ESP_ERR_WIFI_NOT_STARTED) {
        ESP_LOGW(TAG, "Failed to release scan results: %s", esp_err_to_name(err));
    }
}

static void log_country(void)
{
    wifi_country_t country = {0};
    esp_err_t err = esp_wifi_get_country(&country);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read Wi-Fi country: %s", esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "Wi-Fi country: cc=%c%c start_channel=%u channels=%u policy=%s", country.cc[0],
             country.cc[1], (unsigned)country.schan, (unsigned)country.nchan,
             country.policy == WIFI_COUNTRY_POLICY_MANUAL ? "manual" : "auto");
}

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "NVS initialized");
        return ESP_OK;
    }

    /* Do not erase NVS automatically. Factory data may still occupy this partition. */
    ESP_LOGE(TAG, "NVS init failed: %s; continuing without Wi-Fi", esp_err_to_name(err));
    return err;
}

static esp_err_t init_wifi_stack(esp_event_handler_instance_t *wifi_handler)
{
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_netif_t *sta_netif;
    esp_err_t err;

    err = esp_netif_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_netif init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Default event loop failed: %s", esp_err_to_name(err));
        return err;
    }

    sta_netif = esp_netif_create_default_wifi_sta();
    if (sta_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create default STA netif");
        return ESP_FAIL;
    }

    err = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL,
                                              wifi_handler);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi event handler registration failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi RAM storage setup failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi STA mode failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi start failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "Wi-Fi initialized in station mode; not connecting");
    return ESP_OK;
}

static bool collect_scan_results(uint32_t duration_ms)
{
    uint16_t ap_count = 0;
    uint16_t logged = 0;
    wifi_ap_record_t record;
    wifi_discovery_snapshot_t snapshot = {
        .state = WIFI_DISCOVERY_COMPLETED,
        .error = WIFI_DISCOVERY_ERR_NONE,
        .duration_ms = duration_ms,
    };
    esp_err_t err = esp_wifi_scan_get_ap_num(&ap_count);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read scan count: %s", esp_err_to_name(err));
        release_scan_results();
        return false;
    }

    snapshot.ap_count = ap_count;
    ESP_LOGI(TAG, "Scan found %u access point(s)", (unsigned)ap_count);

    for (;;) {
        char raw[WIFI_SCAN_SSID_MAX_LEN + 1];
        wifi_discovery_ap_t ap = {0};

        err = esp_wifi_scan_get_ap_record(&record);
        if (err == ESP_FAIL) {
            break;
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to read scan record: %s", esp_err_to_name(err));
            break;
        }

        copy_ssid(raw, record.ssid);
        wifi_discovery_sanitize_ssid(ap.ssid, sizeof(ap.ssid), raw);
        ap.rssi = record.rssi;
        ap.channel = record.primary;
        wifi_discovery_consider_ap(snapshot.top, &snapshot.top_count, WIFI_DISCOVERY_TOP_APS, &ap);

        if (logged >= WIFI_SCAN_MAX_LOGGED_APS) {
            continue;
        }

        ESP_LOGI(TAG, "AP ssid=\"%s\" rssi=%d dBm channel=%u auth=%s", raw[0] != '\0' ? raw : "(hidden)",
                 (int)record.rssi, (unsigned)record.primary, auth_mode_name(record.authmode));
        logged++;
    }

    if (ap_count > logged) {
        ESP_LOGI(TAG, "Logged %u of %u access point(s)", (unsigned)logged, (unsigned)ap_count);
    }

    /* get_ap_record() frees one record at a time. Clear anything left behind. */
    release_scan_results();
    publish_results(&snapshot);
    return true;
}

static void run_scan(void)
{
    EventBits_t bits;
    int64_t start_us;
    uint32_t duration_ms;
    esp_err_t err;

    bits = xEventGroupWaitBits(s_events, WIFI_SCAN_STA_STARTED_BIT, pdTRUE, pdTRUE,
                               pdMS_TO_TICKS(WIFI_SCAN_STA_START_TIMEOUT_MS));
    if ((bits & WIFI_SCAN_STA_STARTED_BIT) == 0) {
        ESP_LOGE(TAG, "Timed out waiting for station start; scan skipped");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_TIMEOUT);
        return;
    }

    log_country();
    log_heap("after Wi-Fi initialization");

    s_scan_status = 1;
    xEventGroupClearBits(s_events, WIFI_SCAN_DONE_BIT);
    start_us = esp_timer_get_time();
    publish_state(WIFI_DISCOVERY_SCANNING, WIFI_DISCOVERY_ERR_NONE);
    ESP_LOGI(TAG, "Scan started");

    err = esp_wifi_scan_start(NULL, false);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Scan start failed: %s", esp_err_to_name(err));
        release_scan_results();
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_SCAN);
        return;
    }

    bits = xEventGroupWaitBits(s_events, WIFI_SCAN_DONE_BIT, pdTRUE, pdTRUE,
                               pdMS_TO_TICKS(WIFI_SCAN_DONE_TIMEOUT_MS));
    duration_ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);

    if ((bits & WIFI_SCAN_DONE_BIT) == 0) {
        ESP_LOGE(TAG, "Scan timed out after %" PRIu32 " ms", duration_ms);
        (void)esp_wifi_scan_stop();
        release_scan_results();
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_TIMEOUT);
        log_heap("after scan timeout");
        return;
    }

    ESP_LOGI(TAG, "Scan completed in %" PRIu32 " ms; status=%" PRIu32, duration_ms, s_scan_status);
    if (s_scan_status != 0) {
        ESP_LOGE(TAG, "Scan finished with failure status");
        release_scan_results();
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_SCAN);
        log_heap("after scan completion");
        return;
    }

    if (!collect_scan_results(duration_ms)) {
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_SCAN);
    }
    log_heap("after scan completion");
}

static void wifi_scan_task(void *arg)
{
    esp_event_handler_instance_t wifi_handler = NULL;

    (void)arg;
    publish_state(WIFI_DISCOVERY_INITIALIZING, WIFI_DISCOVERY_ERR_NONE);
    log_heap("before Wi-Fi initialization");

    if (init_nvs() != ESP_OK) {
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_INIT);
        vTaskDelete(NULL);
        return;
    }

    if (init_wifi_stack(&wifi_handler) != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi initialization failed; continuing without scan");
        if (wifi_handler != NULL) {
            (void)esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_handler);
        }
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_INIT);
        vTaskDelete(NULL);
        return;
    }

    run_scan();

    if (wifi_handler != NULL) {
        (void)esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_handler);
    }
    vTaskDelete(NULL);
}

esp_err_t wifi_scan_start(void)
{
    BaseType_t created;

    if (s_started) {
        return ESP_ERR_INVALID_STATE;
    }

    s_events = xEventGroupCreate();
    if (s_events == NULL) {
        ESP_LOGE(TAG, "Failed to create Wi-Fi event group");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_START);
        return ESP_ERR_NO_MEM;
    }

    created = xTaskCreate(wifi_scan_task, WIFI_SCAN_TASK_NAME, WIFI_SCAN_TASK_STACK_SIZE, NULL,
                          WIFI_SCAN_TASK_PRIORITY, NULL);
    if (created != pdPASS) {
        vEventGroupDelete(s_events);
        s_events = NULL;
        ESP_LOGE(TAG, "Failed to create Wi-Fi scan task");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_START);
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    ESP_LOGI(TAG, "Wi-Fi scan task started");
    return ESP_OK;
}
