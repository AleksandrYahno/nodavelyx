#include "screen_task.h"

#include <stddef.h>

#include "cat_animation.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi_scan.h"

#define SCREEN_TASK_STACK_SIZE 4096
/* Below the sensor poller so rendering never delays sampling. */
#define SCREEN_TASK_PRIORITY 4

static const char *TAG = "screen";

static oled_t *s_oled;
static screen_manager_t s_manager;
static TaskHandle_t s_task;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static screen_snapshot_t s_shared;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void screen_task(void *arg)
{
    static screen_snapshot_t snapshot;
    bool shown_valid = false;
    bool logged_stack = false;
    screen_id_t shown = SCREEN_BOOTING;
    const char *shown_status = CAT_STATUS_BOOTING;

    (void)arg;
    for (;;) {
        portENTER_CRITICAL(&s_lock);
        snapshot = s_shared;
        portEXIT_CRITICAL(&s_lock);
        wifi_scan_get_snapshot(&snapshot.wifi);

        uint32_t start = now_ms();
        uint32_t wait_ms = screen_manager_step(&s_manager, &s_oled->canvas, &snapshot, start);
        if (!shown_valid || s_manager.screen != shown || s_manager.status != shown_status) {
            shown_valid = true;
            shown = s_manager.screen;
            shown_status = s_manager.status;
            switch (shown) {
            case SCREEN_BOOTING:
                ESP_LOGI(TAG, "Showing loader: %s", CAT_STATUS_BOOTING);
                break;
            case SCREEN_WIFI_SCAN:
                ESP_LOGI(TAG, "Showing loader: %s", CAT_STATUS_SCANNING_WIFI);
                break;
            case SCREEN_WIFI_RESULTS:
                ESP_LOGI(TAG, "Showing Wi-Fi results");
                break;
            case SCREEN_WIFI_FAILED:
                ESP_LOGI(TAG, "Showing scan failed");
                break;
            case SCREEN_LOADER:
                ESP_LOGI(TAG, "Showing loader: %s", shown_status != NULL ? shown_status : CAT_STATUS_RETRYING);
                break;
            case SCREEN_DASHBOARD:
            default:
                if (shown_status != NULL) {
                    ESP_LOGI(TAG, "Showing dashboard: %s", shown_status);
                } else {
                    ESP_LOGI(TAG, "Showing dashboard");
                }
                break;
            }
        }
        /* The driver logs failures and retries on its own. */
        uint32_t flush_ms = now_ms();
        bool flushed = oled_flush(s_oled, flush_ms) == ESP_OK;
        screen_manager_note_flush(&s_manager, now_ms(), flushed);

        if (!logged_stack && s_manager.startup_complete) {
            logged_stack = true;
            ESP_LOGI(TAG, "Display task stack high-water mark: %u bytes",
                     (unsigned)uxTaskGetStackHighWaterMark(NULL));
        }

        uint32_t spent = now_ms() - start;
        wait_ms = spent < wait_ms ? wait_ms - spent : 0;
        /* Round up to whole ticks and always yield at least one. */
        TickType_t ticks = pdMS_TO_TICKS(wait_ms + portTICK_PERIOD_MS - 1);
        ulTaskNotifyTake(pdTRUE, ticks > 0 ? ticks : 1);
    }
}

esp_err_t screen_task_start(oled_t *oled, const status_screen_config_t *config,
                            const screen_snapshot_t *initial)
{
    TaskHandle_t task = NULL;

    if (oled == NULL || config == NULL || initial == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_task != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    s_oled = oled;
    s_shared = *initial;
    screen_manager_init(&s_manager, config, now_ms());
    if (xTaskCreate(screen_task, "screen", SCREEN_TASK_STACK_SIZE, NULL, SCREEN_TASK_PRIORITY, &task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_task = task;
    return ESP_OK;
}

void screen_task_publish(const screen_snapshot_t *snapshot)
{
    if (s_task == NULL || snapshot == NULL) {
        return;
    }
    portENTER_CRITICAL(&s_lock);
    s_shared = *snapshot;
    portEXIT_CRITICAL(&s_lock);
    xTaskNotifyGive(s_task);
}
