#pragma once

#include "esp_err.h"
#include "wifi_discovery.h"

/*
 * Starts one asynchronous Wi-Fi scan in station mode.
 *
 * wifi_scan_start() creates a dedicated task and returns immediately. The
 * task initializes NVS and the Wi-Fi stack, scans once, logs nearby access
 * points, and then exits. It does not connect to an access point and it does
 * not store credentials.
 *
 * Discovery state and copied scan results are published through
 * wifi_scan_get_snapshot(). The Wi-Fi task never touches the OLED.
 *
 * A start failure is returned to the caller. Later Wi-Fi or scan failures are
 * logged by the scan task. Initialization uses checked ESP-IDF calls and does
 * not abort the application. In both cases the sensor poller and display task
 * keep running. Recoverable initialization errors are handled here. Internal
 * fatal assertions inside ESP-IDF cannot be universally intercepted. After a
 * successful initialization the Wi-Fi stack stays up. The scan event group is
 * released only after the event handler cannot run, or after an event loop
 * owned by this task has been destroyed.
 *
 * Call wifi_scan_start() once from the startup context, after the display
 * and poller have been started. A second call returns ESP_ERR_INVALID_STATE.
 */
esp_err_t wifi_scan_start(void);

/* Copies the latest discovery snapshot. Safe to call from the display task. */
void wifi_scan_get_snapshot(wifi_discovery_snapshot_t *out);
