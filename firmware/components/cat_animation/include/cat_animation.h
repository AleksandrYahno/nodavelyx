#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "oled_canvas.h"

/*
 * Portable compact cat animation for a 128x64 canvas.
 * Artwork is original 32x20 pixel art. The frame shown depends only on the
 * time elapsed since the animation started, and the sequence loops.
 *
 * Status labels are optional. SCANNING and SYNCING are reserved for later
 * network states and are not selected by the current screen manager.
 */

#define CAT_ANIMATION_WIDTH 128
#define CAT_ANIMATION_HEIGHT 64
#define CAT_ANIMATION_FRAMES 12
#define CAT_ANIMATION_FRAME_MS 140 /* about 7 frames per second */

#define CAT_ART_WIDTH 32
#define CAT_ART_HEIGHT 20
#define CAT_ART_X 48
#define CAT_ART_Y 20

#define CAT_STATUS_Y 43
#define CAT_ACTIVITY_Y 55
#define CAT_ACTIVITY_HEIGHT 4

#define CAT_ANIMATION_COMPACT_WIDTH 16
#define CAT_ANIMATION_COMPACT_HEIGHT 10
#define CAT_ANIMATION_INLINE_WIDTH 12
#define CAT_ANIMATION_INLINE_HEIGHT 7

#define CAT_STATUS_BOOTING "BOOTING..."
#define CAT_STATUS_LOADING "LOADING..."
#define CAT_STATUS_RETRYING "RETRYING..."
#define CAT_STATUS_UNAVAILABLE "UNAVAILABLE"
#define CAT_STATUS_SCANNING "SCANNING"
#define CAT_STATUS_SCANNING_WIFI "SCANNING WI-FI"
#define CAT_STATUS_SYNCING "SYNCING"

bool cat_animation_supported(const oled_canvas_t *canvas);

/* Frame index in 0..CAT_ANIMATION_FRAMES-1 for the given elapsed time. */
unsigned cat_animation_frame_at(uint32_t elapsed_ms);

/* Milliseconds until the next frame, in 1..CAT_ANIMATION_FRAME_MS. */
uint32_t cat_animation_ms_to_next(uint32_t elapsed_ms);

/*
 * Draws one loader frame in the active viewport. status may be NULL. Returns
 * false and leaves the canvas untouched on bad input.
 */
bool cat_animation_draw(oled_canvas_t *canvas, unsigned frame, const char *status);

/*
 * Draws a 16x10 downscale of one frame at (x, y). Returns false on bad input
 * and leaves the canvas untouched.
 */
bool cat_animation_draw_compact(oled_canvas_t *canvas, int x, int y, unsigned frame);

/*
 * Draws a 12x7 inline cat face at (x, y) for tight dashboard recovery space.
 */
bool cat_animation_draw_inline(oled_canvas_t *canvas, int x, int y, unsigned frame);
