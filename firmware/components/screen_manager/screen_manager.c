#include "screen_manager.h"

#include <stddef.h>

#include "cat_animation.h"

screen_id_t screen_manager_screen_at(uint32_t elapsed_ms)
{
    return elapsed_ms % SCREEN_CYCLE_MS < SCREEN_DASHBOARD_MS ? SCREEN_DASHBOARD : SCREEN_CAT;
}

void screen_manager_init(screen_manager_t *manager, const status_screen_config_t *config, uint32_t now_ms)
{
    *manager = (screen_manager_t){.config = *config, .start_ms = now_ms, .screen = SCREEN_DASHBOARD};
}

static uint32_t min_u32(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

uint32_t screen_manager_step(screen_manager_t *manager, oled_canvas_t *canvas,
                             const screen_snapshot_t *snapshot, uint32_t now_ms)
{
    uint32_t elapsed = now_ms - manager->start_ms;
    uint32_t phase = elapsed % SCREEN_CYCLE_MS;

    /* Keep the origin recent so clock wraparound cannot shift the phase. */
    manager->start_ms += elapsed - phase;

    if (screen_manager_screen_at(phase) == SCREEN_CAT && cat_animation_supported(canvas)) {
        uint32_t cat_ms = phase - SCREEN_DASHBOARD_MS;
        unsigned frame = cat_animation_frame_at(cat_ms);
        if (!manager->started || manager->screen != SCREEN_CAT || manager->frame != frame) {
            cat_animation_draw(canvas, frame);
        }
        manager->started = true;
        manager->screen = SCREEN_CAT;
        manager->frame = frame;
        return min_u32(cat_animation_ms_to_next(cat_ms), SCREEN_CYCLE_MS - phase);
    }

    status_screen_draw(canvas, &manager->config,
                       snapshot->has_climate ? &snapshot->climate : NULL,
                       snapshot->has_light ? &snapshot->light : NULL);
    manager->started = true;
    manager->screen = SCREEN_DASHBOARD;
    uint32_t left = (phase < SCREEN_DASHBOARD_MS ? SCREEN_DASHBOARD_MS : SCREEN_CYCLE_MS) - phase;
    return min_u32(left, SCREEN_MAX_WAIT_MS);
}
