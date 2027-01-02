#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "oled_canvas.h"
#include "sensor.h"
#include "wifi_connection.h"
#include "wifi_discovery.h"

/*
 * Portable status screens for climate, light, and last-scan network count.
 * A NULL state shows "N/A", a state not yet polled shows "--", and a failed
 * state also shows "--" so a stale reading is never presented as current.
 *
 * Discovery results and connection state are independent. A completed scan
 * never produces an ONLINE header.
 */

#define STATUS_SCREEN_TEXT_LEN 16
#define STATUS_SCREEN_MARGIN OLED_UI_MARGIN

#define STATUS_DASH_TEMP_Y 20
#define STATUS_DASH_HUM_Y 30
#define STATUS_DASH_LIGHT_Y 40
#define STATUS_DASH_FOOTER_RULE_Y 50
#define STATUS_DASH_FOOTER_Y 55

#define STATUS_WIFI_ROW0_Y 22
#define STATUS_WIFI_ROW_STEP 14
#define STATUS_WIFI_COMPACT_ROW0_Y 12
#define STATUS_WIFI_COMPACT_ROW_STEP 8

#define STATUS_ICON_WIFI_W 11
#define STATUS_ICON_WIFI_H 9
#define STATUS_ICON_BARS_W 9
#define STATUS_ICON_BARS_H 7

typedef struct {
    int light_dark_level; /* raw level (0 or 1) that means darkness */
    bool show_border;     /* outline the assumed panel size */
} status_screen_config_t;

void status_screen_value(const sensor_state_t *state, sensor_quantity_t quantity, char *buf, size_t size);
void status_screen_light(const sensor_state_t *state, int dark_level, char *buf, size_t size);
void status_screen_scan_label(const wifi_discovery_snapshot_t *wifi, char *buf, size_t size);

void status_screen_draw_header(oled_canvas_t *canvas, const char *left, const char *right);
void status_screen_draw_wifi_icon(oled_canvas_t *canvas, int x, int y,
                                  const wifi_connection_snapshot_t *connection,
                                  wifi_discovery_state_t discovery, unsigned frame);
void status_screen_draw_signal_bars(oled_canvas_t *canvas, int x, int y, unsigned bars);

void status_screen_draw(oled_canvas_t *canvas, const status_screen_config_t *config,
                        const sensor_state_t *climate, const sensor_state_t *light,
                        const wifi_discovery_snapshot_t *wifi,
                        const wifi_connection_snapshot_t *connection);

void status_screen_draw_recovery(oled_canvas_t *canvas, const status_screen_config_t *config,
                                 const sensor_state_t *climate, const sensor_state_t *light,
                                 const wifi_discovery_snapshot_t *wifi,
                                 const wifi_connection_snapshot_t *connection,
                                 const char *recovery_status, unsigned recovery_frame);

void status_screen_draw_wifi_results(oled_canvas_t *canvas, const wifi_discovery_snapshot_t *wifi);
void status_screen_draw_scan_failed(oled_canvas_t *canvas);
