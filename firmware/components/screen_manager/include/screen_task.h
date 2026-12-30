#pragma once

#include "esp_err.h"
#include "oled.h"
#include "screen_manager.h"

/*
 * Starts the single display task. After a successful start, only that task
 * touches the oled object. Call once from the startup context, before any
 * task that publishes readings is started.
 */
esp_err_t screen_task_start(oled_t *oled, const status_screen_config_t *config,
                            const screen_snapshot_t *initial);

/*
 * Hands the latest readings to the display task and wakes it. Safe to call
 * from the poller task. It never waits for I2C. Ignored before start.
 */
void screen_task_publish(const screen_snapshot_t *snapshot);
