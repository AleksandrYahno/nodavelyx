#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "oled_canvas.h"

/*
 * Portable full-screen cat animation for a 128x64 canvas.
 * Frames are stored in read-only memory. The frame shown depends only on the
 * time elapsed since the animation started, and the sequence loops.
 */

#define CAT_ANIMATION_WIDTH 128
#define CAT_ANIMATION_HEIGHT 64
#define CAT_ANIMATION_FRAMES 12
#define CAT_ANIMATION_FRAME_MS 140 /* about 7 frames per second */

bool cat_animation_supported(const oled_canvas_t *canvas);

/* Frame index in 0..CAT_ANIMATION_FRAMES-1 for the given elapsed time. */
unsigned cat_animation_frame_at(uint32_t elapsed_ms);

/* Milliseconds until the next frame, in 1..CAT_ANIMATION_FRAME_MS. */
uint32_t cat_animation_ms_to_next(uint32_t elapsed_ms);

/* Draws one frame. Returns false and leaves the canvas untouched on bad input. */
bool cat_animation_draw(oled_canvas_t *canvas, unsigned frame);
