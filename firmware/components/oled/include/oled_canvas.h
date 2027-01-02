#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Portable monochrome framebuffer in SSD1306/SH1106 page layout. */

#define OLED_MAX_WIDTH 128
#define OLED_MAX_HEIGHT 64

/*
 * Dual-color 128x64 panels physically split the glass. The framebuffer stays
 * monochrome. Rows 0-15 are the system header band; rows 16-63 are content.
 */
#define OLED_UI_HEADER_HEIGHT 16
#define OLED_UI_HEADER_TEXT_Y 4
#define OLED_UI_HEADER_RULE_Y 15
#define OLED_UI_CONTENT_TOP 16
#define OLED_UI_MARGIN 4

#define OLED_FONT_WIDTH 5
#define OLED_FONT_HEIGHT 7
#define OLED_FONT_ADVANCE 6

typedef struct {
    int width;
    int height;
    uint8_t pixels[OLED_MAX_WIDTH * OLED_MAX_HEIGHT / 8];
} oled_canvas_t;

void oled_canvas_init(oled_canvas_t *canvas, int width, int height);
void oled_canvas_clear(oled_canvas_t *canvas);
void oled_canvas_set(oled_canvas_t *canvas, int x, int y);
void oled_canvas_unset(oled_canvas_t *canvas, int x, int y);
bool oled_canvas_get(const oled_canvas_t *canvas, int x, int y);
void oled_canvas_border(oled_canvas_t *canvas);

/* Header band height. Zero on panels shorter than 64 rows. */
int oled_canvas_header_height(const oled_canvas_t *canvas);

/* First content row below the header band. */
int oled_canvas_content_top(const oled_canvas_t *canvas);

void oled_canvas_hline(oled_canvas_t *canvas, int x, int y, int width);

/* Pixel width of 5x7 text at the given scale, using 6 px advance. */
int oled_canvas_text_width(int scale, const char *text);

/* Draws 5x7 text. Lowercase is drawn as uppercase. Returns the next x. */
int oled_canvas_text(oled_canvas_t *canvas, int x, int y, int scale, const char *text);
