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
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#define WIFI_SCAN_TASK_STACK_SIZE 8192
/* Below the display task so discovery never delays sampling or rendering. */
#define WIFI_SCAN_TASK_PRIORITY 3
#define WIFI_SCAN_TASK_NAME "wifi_scan"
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

typedef struct {
    bool loop_owned;
    bool sta_created;
    bool handler_registered;
    bool wifi_inited;
    bool wifi_started;
    esp_netif_t *sta_netif;
    esp_event_handler_instance_t handler;
} wifi_stack_t;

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

static void log_stack_high_water(void)
{
    ESP_LOGI(TAG, "Wi-Fi scan task stack high-water mark: %u bytes",
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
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

static EventGroupHandle_t scan_events(void)
{
    EventGroupHandle_t events;

    portENTER_CRITICAL(&s_lock);
    events = s_events;
    portEXIT_CRITICAL(&s_lock);
    return events;
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    EventGroupHandle_t events;

    (void)arg;

    events = scan_events();
    if (event_base != WIFI_EVENT || events == NULL) {
        return;
    }

    if (event_id == WIFI_EVENT_STA_START) {
        xEventGroupSetBits(events, WIFI_SCAN_STA_STARTED_BIT);
        return;
    }

    if (event_id == WIFI_EVENT_SCAN_DONE) {
        const wifi_event_sta_scan_done_t *done = (const wifi_event_sta_scan_done_t *)event_data;
        s_scan_status = (done != NULL) ? done->status : 1;
        xEventGroupSetBits(events, WIFI_SCAN_DONE_BIT);
    }
}

static void release_scan_results(void)
{
    esp_err_t err = esp_wifi_clear_ap_list();
    if (err != ESP_OK && err != ESP_ERR_WIFI_NOT_INIT && err != ESP_ERR_WIFI_NOT_STARTED) {
        ESP_LOGW(TAG, "Failed to release scan results: %s", esp_err_to_name(err));
    }
}

static void log_cleanup_error(const char *what, esp_err_t err)
{
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "%s failed: %s", what, esp_err_to_name(err));
    }
}

static bool handler_cannot_run(esp_err_t err)
{
    /*
     * ESP-IDF 5.5 instance unregister must use the same base and ID as
     * registration. WIFI_EVENT + ESP_EVENT_ANY_ID matches that registration.
     * ESP_OK means the instance is gone; if another task was dispatching,
     * unregister waited until that dispatch finished. ESP_ERR_NOT_FOUND
     * means the instance is already absent. ESP_ERR_INVALID_STATE means the
     * default loop is not present, so it cannot dispatch the handler.
     */
    return err == ESP_OK || err == ESP_ERR_NOT_FOUND || err == ESP_ERR_INVALID_STATE;
}

static bool unregister_scan_handler(wifi_stack_t *stack)
{
    esp_err_t err;

    if (stack == NULL || !stack->handler_registered) {
        return true;
    }

    err = esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, stack->handler);
    if (!handler_cannot_run(err)) {
        log_cleanup_error("Wi-Fi event handler unregister", err);
        return false;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi event handler already inactive: %s", esp_err_to_name(err));
    }
    stack->handler_registered = false;
    stack->handler = NULL;
    return true;
}

static void release_event_group(void)
{
    EventGroupHandle_t events;

    portENTER_CRITICAL(&s_lock);
    events = s_events;
    s_events = NULL;
    portEXIT_CRITICAL(&s_lock);

    if (events != NULL) {
        vEventGroupDelete(events);
    }
}

static void release_temporary_scan_resources(wifi_stack_t *stack, bool event_loop_destroyed)
{
    bool handler_removed = unregister_scan_handler(stack);

    if (!wifi_discovery_may_release_scan_events(handler_removed, event_loop_destroyed)) {
        /* Keep the event group so a live handler cannot touch freed memory. */
        ESP_LOGW(TAG, "Leaving the scan event group allocated; handler may still run");
        return;
    }
    release_event_group();
}

static void destroy_sta_netif(wifi_stack_t *stack)
{
    esp_err_t err;

    if (stack == NULL || !stack->sta_created || stack->sta_netif == NULL) {
        return;
    }

    err = esp_wifi_clear_default_wifi_driver_and_handlers(stack->sta_netif);
    log_cleanup_error("Default Wi-Fi STA handler cleanup", err);
    esp_netif_destroy(stack->sta_netif);
    stack->sta_netif = NULL;
    stack->sta_created = false;
}

static bool destroy_owned_event_loop(wifi_stack_t *stack)
{
    esp_err_t err;

    if (stack == NULL || !stack->loop_owned) {
        return false;
    }

    err = esp_event_loop_delete_default();
    log_cleanup_error("Default event loop delete", err);
    if (err != ESP_OK) {
        return false;
    }
    stack->loop_owned = false;
    return true;
}

static void unwind_wifi_stack(wifi_stack_t *stack)
{
    bool handler_removed;
    bool loop_destroyed;

    if (stack == NULL) {
        release_temporary_scan_resources(NULL, false);
        return;
    }

    if (stack->wifi_started) {
        log_cleanup_error("Wi-Fi stop", esp_wifi_stop());
        stack->wifi_started = false;
    }
    if (stack->wifi_inited) {
        log_cleanup_error("Wi-Fi deinit", esp_wifi_deinit());
        stack->wifi_inited = false;
    }

    /* Unregister while the event loop is still present, then drop owned resources. */
    handler_removed = unregister_scan_handler(stack);
    destroy_sta_netif(stack);
    loop_destroyed = destroy_owned_event_loop(stack);
    if (!wifi_discovery_may_release_scan_events(handler_removed, loop_destroyed)) {
        ESP_LOGW(TAG, "Leaving the scan event group allocated; handler may still run");
        return;
    }
    release_event_group();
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

static esp_err_t create_sta_netif(wifi_stack_t *stack)
{
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_WIFI_STA();
    esp_err_t err;

    stack->sta_netif = esp_netif_new(&cfg);
    if (stack->sta_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create STA netif");
        return ESP_ERR_NO_MEM;
    }
    stack->sta_created = true;

    err = esp_netif_attach_wifi_station(stack->sta_netif);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "STA netif attach failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_set_default_wifi_sta_handlers();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Default STA handlers failed: %s", esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

static esp_err_t init_wifi_stack(wifi_stack_t *stack)
{
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err;

    err = esp_netif_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_netif init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err == ESP_OK) {
        stack->loop_owned = true;
    } else if (err == ESP_ERR_INVALID_STATE) {
        /* Another component already owns the default loop. Use it and do not delete it. */
        ESP_LOGW(TAG, "Default event loop already exists; leaving it allocated");
    } else {
        ESP_LOGE(TAG, "Default event loop failed: %s", esp_err_to_name(err));
        return err;
    }

    err = create_sta_netif(stack);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL,
                                              &stack->handler);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi event handler registration failed: %s", esp_err_to_name(err));
        return err;
    }
    stack->handler_registered = true;

    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi init failed: %s", esp_err_to_name(err));
        return err;
    }
    stack->wifi_inited = true;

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
    stack->wifi_started = true;

    ESP_LOGI(TAG, "Wi-Fi initialized in station mode; not connecting");
    return ESP_OK;
}

static bool collect_scan_results(uint32_t duration_ms)
{
    uint16_t ap_count = 0;
    wifi_ap_record_t record;
    wifi_discovery_collect_t collect;
    esp_err_t err = esp_wifi_scan_get_ap_num(&ap_count);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read scan count: %s", esp_err_to_name(err));
        release_scan_results();
        return false;
    }

    wifi_discovery_collect_begin(&collect, ap_count, duration_ms);
    ESP_LOGI(TAG, "Scan found %u access point(s)", (unsigned)ap_count);

    for (;;) {
        char raw[WIFI_SCAN_SSID_MAX_LEN + 1];
        char logged[WIFI_DISCOVERY_LOG_SSID_MAX + 1];

        err = esp_wifi_scan_get_ap_record(&record);
        if (err == ESP_FAIL) {
            break;
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to read scan record: %s", esp_err_to_name(err));
            wifi_discovery_collect_fail(&collect);
            break;
        }

        copy_ssid(raw, record.ssid);
        if (wifi_discovery_collect_add(&collect, raw, record.rssi, record.primary)) {
            wifi_discovery_log_ssid(logged, sizeof(logged), raw);
            ESP_LOGI(TAG, "AP ssid=\"%s\" rssi=%d dBm channel=%u auth=%s", logged, (int)record.rssi,
                     (unsigned)record.primary, auth_mode_name(record.authmode));
        }
    }

    wifi_discovery_collect_end(&collect);
    if (collect.retrieved > collect.logged) {
        ESP_LOGI(TAG, "Logged %u of %u retrieved access point(s)", (unsigned)collect.logged,
                 (unsigned)collect.retrieved);
    }
    if (!wifi_discovery_collect_succeeded(&collect)) {
        ESP_LOGE(TAG, "Scan result collection failed: expected %u, retrieved %u",
                 (unsigned)collect.expected, (unsigned)collect.retrieved);
    }

    /* get_ap_record() frees one record at a time. Clear anything left behind. */
    release_scan_results();
    if (wifi_discovery_collect_succeeded(&collect)) {
        publish_results(&collect.snapshot);
        return true;
    }
    return false;
}

static void run_scan(void)
{
    EventBits_t bits;
    int64_t start_us;
    uint32_t duration_ms;
    esp_err_t err;
    EventGroupHandle_t events = scan_events();

    if (events == NULL) {
        ESP_LOGE(TAG, "Scan event group is missing; scan skipped");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_START);
        return;
    }

    bits = xEventGroupWaitBits(events, WIFI_SCAN_STA_STARTED_BIT, pdTRUE, pdTRUE,
                               pdMS_TO_TICKS(WIFI_SCAN_STA_START_TIMEOUT_MS));
    if ((bits & WIFI_SCAN_STA_STARTED_BIT) == 0) {
        ESP_LOGE(TAG, "Timed out waiting for station start; scan skipped");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_TIMEOUT);
        return;
    }

    log_country();
    log_heap("after Wi-Fi initialization");

    s_scan_status = 1;
    xEventGroupClearBits(events, WIFI_SCAN_DONE_BIT);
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

    bits = xEventGroupWaitBits(events, WIFI_SCAN_DONE_BIT, pdTRUE, pdTRUE,
                               pdMS_TO_TICKS(WIFI_SCAN_DONE_TIMEOUT_MS));
    duration_ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);

    if ((bits & WIFI_SCAN_DONE_BIT) == 0) {
        ESP_LOGE(TAG, "Scan timed out after %" PRIu32 " ms", duration_ms);
        log_cleanup_error("Wi-Fi scan stop", esp_wifi_scan_stop());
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
    wifi_stack_t stack = {0};

    (void)arg;
    publish_state(WIFI_DISCOVERY_INITIALIZING, WIFI_DISCOVERY_ERR_NONE);
    log_heap("before Wi-Fi initialization");

    if (init_nvs() != ESP_OK) {
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_INIT);
        release_temporary_scan_resources(&stack, false);
        log_stack_high_water();
        vTaskDelete(NULL);
        return;
    }

    if (init_wifi_stack(&stack) != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi initialization failed; continuing without scan");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_INIT);
        unwind_wifi_stack(&stack);
        log_stack_high_water();
        vTaskDelete(NULL);
        return;
    }

    run_scan();
    /* ADR 0007: keep the successfully initialized Wi-Fi stack after discovery. */
    release_temporary_scan_resources(&stack, false);
    log_stack_high_water();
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
        release_event_group();
        ESP_LOGE(TAG, "Failed to create Wi-Fi scan task");
        publish_state(WIFI_DISCOVERY_FAILED, WIFI_DISCOVERY_ERR_START);
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    ESP_LOGI(TAG, "Wi-Fi scan task started");
    return ESP_OK;
}
