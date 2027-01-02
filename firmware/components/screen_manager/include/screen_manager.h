#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "oled_canvas.h"
#include "sensor.h"
#include "status_screen.h"
#include "wifi_connection.h"
#include "wifi_discovery.h"

/*
 * Portable screen scheduling and rendering.
 *
 * Startup always shows the full-screen cat for at least SCREEN_BOOT_MS after
 * the first successful flush. Wi-Fi discovery screens follow, then the
 * dashboard remains visible during normal operation. A compact cat overlay
 * marks a partial sensor failure without hiding valid readings.
 * Canvases other than 128x64 skip the full-screen cat.
 *
 * Results and scan-failure durations start after those screens are
 * successfully flushed. If the OLED never accepts a frame,
 * SCREEN_OLED_FALLBACK_MS bounds the wait so the dashboard stays reachable.
 * Discovery is given SCREEN_WIFI_WAIT_MS from the first successful boot
 * flush, or from init when the OLED is unavailable.
 */

#define SCREEN_MAX_WAIT_MS 1000
#define SCREEN_BOOT_MS 2000
#define SCREEN_WIFI_SCAN_MIN_MS 1500
#define SCREEN_WIFI_RESULTS_MS 5000
#define SCREEN_WIFI_FAILED_MS 1500
#define SCREEN_WIFI_WAIT_MS 30000
#define SCREEN_OLED_FALLBACK_MS 10000
#define SCREEN_UNAVAILABLE_FAILURES 5
#define SCREEN_INLINE_CAT_X 112
#define SCREEN_INLINE_CAT_Y 55

typedef enum {
    SCREEN_BOOTING = 0,
    SCREEN_WIFI_SCAN,
    SCREEN_WIFI_RESULTS,
    SCREEN_WIFI_FAILED,
    SCREEN_DASHBOARD,
    SCREEN_LOADER,
} screen_id_t;

typedef struct {
    bool has_climate;
    bool has_light;
    sensor_state_t climate;
    sensor_state_t light;
    wifi_discovery_snapshot_t wifi;
    wifi_connection_snapshot_t connection;
} screen_snapshot_t;

typedef struct {
    status_screen_config_t config;
    uint32_t start_ms;
    uint32_t anim_start_ms;
    uint32_t boot_frame_ms;
    uint32_t phase_start_ms;
    uint32_t phase_frame_ms;
    bool started;
    bool animating;
    bool boot_frame_seen;
    bool phase_frame_seen;
    bool startup_complete;
    screen_id_t screen;
    unsigned frame;
    const char *status;
} screen_manager_t;

void screen_manager_init(screen_manager_t *manager, const status_screen_config_t *config, uint32_t now_ms);

/*
 * Records whether the last rendered frame reached the panel. Pass the
 * timestamp captured after the flush attempt. The startup timer starts at
 * the first successful flush of the boot animation. Results and failure
 * screens start their visibility timers the same way.
 */
void screen_manager_note_flush(screen_manager_t *manager, uint32_t now_ms, bool ok);

/*
 * Renders the screen for now_ms into the canvas and returns how many
 * milliseconds to wait before the next step (1..SCREEN_MAX_WAIT_MS).
 */
uint32_t screen_manager_step(screen_manager_t *manager, oled_canvas_t *canvas,
                             const screen_snapshot_t *snapshot, uint32_t now_ms);
