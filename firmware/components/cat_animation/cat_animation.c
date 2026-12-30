#include "cat_animation.h"

#include <stddef.h>
#include <string.h>

#define CAT_ANIMATION_FRAME_BYTES (CAT_ANIMATION_WIDTH * CAT_ANIMATION_HEIGHT / 8)

#include "cat_frames.inc"

bool cat_animation_supported(const oled_canvas_t *canvas)
{
    return canvas != NULL && canvas->width == CAT_ANIMATION_WIDTH && canvas->height == CAT_ANIMATION_HEIGHT;
}

unsigned cat_animation_frame_at(uint32_t elapsed_ms)
{
    return (elapsed_ms / CAT_ANIMATION_FRAME_MS) % CAT_ANIMATION_FRAMES;
}

uint32_t cat_animation_ms_to_next(uint32_t elapsed_ms)
{
    return CAT_ANIMATION_FRAME_MS - elapsed_ms % CAT_ANIMATION_FRAME_MS;
}

bool cat_animation_draw(oled_canvas_t *canvas, unsigned frame)
{
    if (!cat_animation_supported(canvas) || frame >= CAT_ANIMATION_FRAMES) {
        return false;
    }
    memcpy(canvas->pixels, s_frames[frame], CAT_ANIMATION_FRAME_BYTES);
    /* Centered in the speech bubble baked into each frame. */
    oled_canvas_text(canvas, 92, 10, 1, "MEOW!");
    return true;
}
