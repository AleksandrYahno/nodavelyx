#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Portable monochrome framebuffer in SSD1306/SH1106 page layout. */

#define OLED_MAX_WIDTH 128
#define OLED_MAX_HEIGHT 64

typedef struct {
    int width;
    int height;
    uint8_t pixels[OLED_MAX_WIDTH * OLED_MAX_HEIGHT / 8];
} oled_canvas_t;

void oled_canvas_init(oled_canvas_t *canvas, int width, int height);
void oled_canvas_clear(oled_canvas_t *canvas);
void oled_canvas_set(oled_canvas_t *canvas, int x, int y);
bool oled_canvas_get(const oled_canvas_t *canvas, int x, int y);
void oled_canvas_border(oled_canvas_t *canvas);

/* Draws 5x7 text. Lowercase is drawn as uppercase. Returns the next x. */
int oled_canvas_text(oled_canvas_t *canvas, int x, int y, int scale, const char *text);
