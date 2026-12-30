#include "screen_task.h"

#include <stddef.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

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
    screen_id_t shown = SCREEN_DASHBOARD;

    (void)arg;
    for (;;) {
        portENTER_CRITICAL(&s_lock);
        snapshot = s_shared;
        portEXIT_CRITICAL(&s_lock);

        uint32_t start = now_ms();
        uint32_t wait_ms = screen_manager_step(&s_manager, &s_oled->canvas, &snapshot, start);
        if (s_manager.screen != shown) {
            shown = s_manager.screen;
            ESP_LOGI(TAG, "Showing %s", shown == SCREEN_CAT ? "cat animation" : "dashboard");
        }
        /* The driver logs failures and retries on its own. */
        (void)oled_flush(s_oled, start);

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
