#include "status_screen.h"

#include <stdio.h>

/* Returns true with a value, or writes the placeholder text and returns false. */
static bool lookup(const sensor_state_t *state, sensor_quantity_t quantity, int32_t *value, char *buf, size_t size)
{
    if (state == NULL) {
        snprintf(buf, size, "N/A");
    } else if (!state->polled) {
        snprintf(buf, size, "--");
    } else if (state->status != SENSOR_OK || !sensor_reading_find(&state->reading, quantity, value)) {
        snprintf(buf, size, "ERR");
    } else {
        return true;
    }
    return false;
}

void status_screen_value(const sensor_state_t *state, sensor_quantity_t quantity, char *buf, size_t size)
{
    int32_t value;

    if (lookup(state, quantity, &value, buf, size)) {
        sensor_format_value(quantity, value, buf, size);
    }
}

void status_screen_light(const sensor_state_t *state, int dark_level, char *buf, size_t size)
{
    int32_t value;

    if (lookup(state, SENSOR_QUANTITY_DIGITAL_LEVEL, &value, buf, size)) {
        snprintf(buf, size, "%s", value == dark_level ? "DARK" : "BRIGHT");
    }
}

static void draw_row(oled_canvas_t *canvas, int y, int scale, const char *label, const char *value)
{
    oled_canvas_text(canvas, 4, y + (scale - 1) * 4, 1, label);
    oled_canvas_text(canvas, 44, y, scale, value);
}

void status_screen_draw(oled_canvas_t *canvas, const status_screen_config_t *config,
                        const sensor_state_t *climate, const sensor_state_t *light)
{
    char temp[STATUS_SCREEN_TEXT_LEN];
    char hum[STATUS_SCREEN_TEXT_LEN];
    char lvl[STATUS_SCREEN_TEXT_LEN];

    status_screen_value(climate, SENSOR_QUANTITY_TEMPERATURE, temp, sizeof(temp));
    status_screen_value(climate, SENSOR_QUANTITY_HUMIDITY, hum, sizeof(hum));
    status_screen_light(light, config->light_dark_level, lvl, sizeof(lvl));

    oled_canvas_clear(canvas);
    if (config->show_border) {
        oled_canvas_border(canvas);
    }

    if (canvas->height >= 64) {
        oled_canvas_text(canvas, 4, 4, 1, "JARVIS");
        draw_row(canvas, 15, 2, "TEMP", temp);
        draw_row(canvas, 33, 2, "HUMID", hum);
        draw_row(canvas, 52, 1, "LIGHT", lvl);
    } else {
        draw_row(canvas, 3, 1, "TEMP", temp);
        draw_row(canvas, 12, 1, "HUMID", hum);
        draw_row(canvas, 21, 1, "LIGHT", lvl);
    }
}
