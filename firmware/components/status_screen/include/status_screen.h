#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "oled_canvas.h"
#include "sensor.h"

/*
 * Portable status screen for temperature, humidity, and light.
 * A NULL state shows "N/A", a state not yet polled shows "--", and a failed
 * state shows "ERR".
 */

#define STATUS_SCREEN_TEXT_LEN 16

typedef struct {
    int light_dark_level; /* raw level (0 or 1) that means darkness */
    bool show_border;     /* outline the assumed panel size */
} status_screen_config_t;

/* Formats one quantity of a sensor state for display. */
void status_screen_value(const sensor_state_t *state, sensor_quantity_t quantity, char *buf, size_t size);

/* Formats the raw light level as "DARK" or "BRIGHT". */
void status_screen_light(const sensor_state_t *state, int dark_level, char *buf, size_t size);

void status_screen_draw(oled_canvas_t *canvas, const status_screen_config_t *config,
                        const sensor_state_t *climate, const sensor_state_t *light);
