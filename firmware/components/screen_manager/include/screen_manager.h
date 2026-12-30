#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "oled_canvas.h"
#include "sensor.h"
#include "status_screen.h"

/*
 * Portable screen scheduling and rendering. Shows the sensor dashboard, then
 * the cat animation, and repeats. The active screen depends only on elapsed
 * time. Canvases other than 128x64 always show the dashboard.
 */

#define SCREEN_DASHBOARD_MS 15000
#define SCREEN_CAT_MS 5000
#define SCREEN_CYCLE_MS (SCREEN_DASHBOARD_MS + SCREEN_CAT_MS)
/* Longest sleep between steps, so display maintenance keeps running. */
#define SCREEN_MAX_WAIT_MS 1000

typedef enum {
    SCREEN_DASHBOARD = 0,
    SCREEN_CAT,
} screen_id_t;

typedef struct {
    bool has_climate;
    bool has_light;
    sensor_state_t climate;
    sensor_state_t light;
} screen_snapshot_t;

typedef struct {
    status_screen_config_t config;
    uint32_t start_ms;
    bool started;
    screen_id_t screen;
    unsigned frame;
} screen_manager_t;

/* Screen active elapsed_ms after start. */
screen_id_t screen_manager_screen_at(uint32_t elapsed_ms);

void screen_manager_init(screen_manager_t *manager, const status_screen_config_t *config, uint32_t now_ms);

/*
 * Renders the screen for now_ms into the canvas and returns how many
 * milliseconds to wait before the next step (1..SCREEN_MAX_WAIT_MS).
 * The dashboard is redrawn from the snapshot on every step.
 */
uint32_t screen_manager_step(screen_manager_t *manager, oled_canvas_t *canvas,
                             const screen_snapshot_t *snapshot, uint32_t now_ms);
