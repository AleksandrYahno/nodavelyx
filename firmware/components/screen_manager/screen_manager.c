#include "screen_manager.h"

#include <stdio.h>
#include <string.h>

#include "cat_animation.h"

void screen_manager_init(screen_manager_t *manager, const status_screen_config_t *config, uint32_t now_ms)
{
    *manager = (screen_manager_t){
        .config = *config,
        .start_ms = now_ms,
        .anim_start_ms = now_ms,
        .phase_start_ms = now_ms,
        .screen = SCREEN_BOOTING,
        .status = CAT_STATUS_BOOTING,
    };
}

void screen_manager_note_flush(screen_manager_t *manager, uint32_t now_ms, bool ok)
{
    if (manager == NULL || !ok) {
        return;
    }
    if (manager->screen == SCREEN_BOOTING && !manager->boot_frame_seen) {
        manager->boot_frame_seen = true;
        manager->boot_frame_ms = now_ms;
    }
    if (!manager->phase_frame_seen) {
        manager->phase_frame_seen = true;
        manager->phase_frame_ms = now_ms;
    }
}

static uint32_t min_u32(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

static bool sensor_ok(bool present, const sensor_state_t *state)
{
    return present && state->polled && state->status == SENSOR_OK;
}

static bool sensor_failed(bool present, const sensor_state_t *state)
{
    return present && state->polled && state->status != SENSOR_OK;
}

static uint32_t sensor_failures(bool present, const sensor_state_t *state)
{
    return present ? state->consecutive_failures : 0;
}

static const char *failure_status(uint32_t failures)
{
    return failures >= SCREEN_UNAVAILABLE_FAILURES ? CAT_STATUS_UNAVAILABLE : CAT_STATUS_RETRYING;
}

static uint32_t animation_wait(screen_manager_t *manager, uint32_t now_ms)
{
    uint32_t anim_ms = now_ms - manager->anim_start_ms;

    manager->frame = cat_animation_frame_at(anim_ms);
    return min_u32(cat_animation_ms_to_next(anim_ms), SCREEN_MAX_WAIT_MS);
}

static void begin_animation(screen_manager_t *manager, uint32_t now_ms)
{
    if (!manager->animating) {
        manager->anim_start_ms = now_ms;
        manager->animating = true;
    }
}

static void enter_screen(screen_manager_t *manager, screen_id_t screen, uint32_t now_ms)
{
    if (manager->screen != screen) {
        manager->phase_start_ms = now_ms;
        manager->phase_frame_seen = false;
        manager->animating = false;
    }
    manager->screen = screen;
}

static uint32_t discovery_origin_ms(const screen_manager_t *manager)
{
    return manager->boot_frame_seen ? manager->boot_frame_ms : manager->start_ms;
}

static bool oled_fallback_due(const screen_manager_t *manager, uint32_t now_ms)
{
    return (now_ms - manager->start_ms) >= SCREEN_OLED_FALLBACK_MS;
}

static bool phase_visible_done(const screen_manager_t *manager, uint32_t now_ms, uint32_t duration_ms)
{
    if (manager->phase_frame_seen) {
        return (now_ms - manager->phase_frame_ms) >= duration_ms;
    }
    return (now_ms - manager->phase_start_ms) >= SCREEN_OLED_FALLBACK_MS;
}

static uint32_t phase_wait_ms(const screen_manager_t *manager, uint32_t now_ms, uint32_t duration_ms)
{
    uint32_t elapsed;
    uint32_t limit;

    if (manager->phase_frame_seen) {
        elapsed = now_ms - manager->phase_frame_ms;
        limit = duration_ms;
    } else {
        elapsed = now_ms - manager->phase_start_ms;
        limit = SCREEN_OLED_FALLBACK_MS;
    }
    if (elapsed >= limit) {
        return 1;
    }
    return limit - elapsed;
}

static bool wifi_busy(wifi_discovery_state_t state)
{
    return state == WIFI_DISCOVERY_INITIALIZING || state == WIFI_DISCOVERY_SCANNING;
}

static void scanning_label(char *buf, size_t size, uint32_t elapsed_ms)
{
    unsigned dots = (elapsed_ms / 400) % 4;
    snprintf(buf, size, "SCANNING WI-FI%.*s", (int)dots, "...");
}

static uint32_t draw_cat(screen_manager_t *manager, oled_canvas_t *canvas, const char *status, uint32_t now_ms)
{
    begin_animation(manager, now_ms);
    animation_wait(manager, now_ms);
    if (cat_animation_supported(canvas)) {
        cat_animation_draw(canvas, manager->frame, status);
    } else {
        oled_canvas_clear(canvas);
        oled_canvas_text(canvas, 4, 12, 1, status);
    }
    manager->status = status;
    return animation_wait(manager, now_ms);
}

static uint32_t draw_dashboard(screen_manager_t *manager, oled_canvas_t *canvas,
                               const screen_snapshot_t *snapshot, uint32_t now_ms)
{
    bool climate_ok = sensor_ok(snapshot->has_climate, &snapshot->climate);
    bool light_ok = sensor_ok(snapshot->has_light, &snapshot->light);
    bool useful = climate_ok || light_ok;
    bool climate_failed = sensor_failed(snapshot->has_climate, &snapshot->climate);
    bool light_failed = sensor_failed(snapshot->has_light, &snapshot->light);

    if (!useful && cat_animation_supported(canvas)) {
        uint32_t failures = sensor_failures(snapshot->has_climate, &snapshot->climate);
        const char *status;

        if (sensor_failures(snapshot->has_light, &snapshot->light) > failures) {
            failures = sensor_failures(snapshot->has_light, &snapshot->light);
        }
        status = failure_status(failures);
        enter_screen(manager, SCREEN_LOADER, now_ms);
        return draw_cat(manager, canvas, status, now_ms);
    }

    if (useful && (climate_failed || light_failed) && cat_animation_supported(canvas)) {
        uint32_t failures = 0;
        const char *status;

        if (climate_failed) {
            failures = snapshot->climate.consecutive_failures;
        }
        if (light_failed && snapshot->light.consecutive_failures > failures) {
            failures = snapshot->light.consecutive_failures;
        }
        status = failure_status(failures);
        begin_animation(manager, now_ms);
        animation_wait(manager, now_ms);
        status_screen_draw_recovery(canvas, &manager->config,
                                    snapshot->has_climate ? &snapshot->climate : NULL,
                                    snapshot->has_light ? &snapshot->light : NULL,
                                    &snapshot->wifi, &snapshot->connection, status, manager->frame);
        cat_animation_draw_inline(canvas, SCREEN_INLINE_CAT_X, SCREEN_INLINE_CAT_Y, manager->frame);
        enter_screen(manager, SCREEN_DASHBOARD, now_ms);
        manager->status = status;
        return animation_wait(manager, now_ms);
    }

    status_screen_draw(canvas, &manager->config,
                       snapshot->has_climate ? &snapshot->climate : NULL,
                       snapshot->has_light ? &snapshot->light : NULL,
                       &snapshot->wifi, &snapshot->connection);
    manager->animating = false;
    enter_screen(manager, SCREEN_DASHBOARD, now_ms);
    manager->status = NULL;
    manager->frame = 0;
    return SCREEN_MAX_WAIT_MS;
}

static uint32_t advance_startup(screen_manager_t *manager, const screen_snapshot_t *snapshot, uint32_t now_ms)
{
    wifi_discovery_state_t wifi = snapshot->wifi.state;
    uint32_t boot_elapsed = manager->boot_frame_seen ? now_ms - manager->boot_frame_ms : 0;
    uint32_t phase_elapsed = now_ms - manager->phase_start_ms;
    uint32_t wait_elapsed = now_ms - discovery_origin_ms(manager);
    bool boot_ready = manager->boot_frame_seen ? boot_elapsed >= SCREEN_BOOT_MS
                                               : oled_fallback_due(manager, now_ms);

    if (!manager->startup_complete && manager->screen == SCREEN_BOOTING) {
        if (!boot_ready) {
            return 0;
        }
        if (wifi == WIFI_DISCOVERY_COMPLETED) {
            enter_screen(manager, SCREEN_WIFI_RESULTS, now_ms);
        } else if (wifi == WIFI_DISCOVERY_FAILED) {
            enter_screen(manager, SCREEN_WIFI_FAILED, now_ms);
        } else if (wifi_busy(wifi)) {
            enter_screen(manager, SCREEN_WIFI_SCAN, now_ms);
        } else if (wait_elapsed >= SCREEN_WIFI_WAIT_MS) {
            enter_screen(manager, SCREEN_WIFI_FAILED, now_ms);
        } else {
            /* Scan has not started yet. Keep the boot animation instead of skipping ahead. */
            return 0;
        }
        return 1;
    }

    if (manager->screen == SCREEN_WIFI_SCAN) {
        if (wifi == WIFI_DISCOVERY_COMPLETED) {
            enter_screen(manager, SCREEN_WIFI_RESULTS, now_ms);
            return 1;
        }
        if (wifi == WIFI_DISCOVERY_FAILED || wait_elapsed >= SCREEN_WIFI_WAIT_MS) {
            enter_screen(manager, SCREEN_WIFI_FAILED, now_ms);
            return 1;
        }
        if (!wifi_busy(wifi) && wifi != WIFI_DISCOVERY_IDLE) {
            enter_screen(manager, SCREEN_WIFI_FAILED, now_ms);
            return 1;
        }
        /* Keep scanning visible while the single scan is still running. */
        if (wifi_busy(wifi) || phase_elapsed < SCREEN_WIFI_SCAN_MIN_MS) {
            return 0;
        }
        enter_screen(manager, SCREEN_WIFI_FAILED, now_ms);
        return 1;
    }

    if (manager->screen == SCREEN_WIFI_RESULTS) {
        if (phase_visible_done(manager, now_ms, SCREEN_WIFI_RESULTS_MS)) {
            manager->startup_complete = true;
            enter_screen(manager, SCREEN_DASHBOARD, now_ms);
            return 1;
        }
        return 0;
    }

    if (manager->screen == SCREEN_WIFI_FAILED) {
        if (phase_visible_done(manager, now_ms, SCREEN_WIFI_FAILED_MS)) {
            manager->startup_complete = true;
            enter_screen(manager, SCREEN_DASHBOARD, now_ms);
            return 1;
        }
        return 0;
    }

    return 0;
}

uint32_t screen_manager_step(screen_manager_t *manager, oled_canvas_t *canvas,
                             const screen_snapshot_t *snapshot, uint32_t now_ms)
{
    screen_snapshot_t empty = {0};
    static char scan_status[20];
    uint32_t wait_ms;

    if (snapshot == NULL) {
        snapshot = &empty;
    }

    manager->started = true;

    if (!manager->startup_complete) {
        if (advance_startup(manager, snapshot, now_ms) != 0) {
            /* Re-evaluate immediately after a transition so the new screen draws now. */
        }

        if (manager->screen == SCREEN_BOOTING) {
            return draw_cat(manager, canvas, CAT_STATUS_BOOTING, now_ms);
        }
        if (manager->screen == SCREEN_WIFI_SCAN) {
            scanning_label(scan_status, sizeof(scan_status), now_ms - manager->phase_start_ms);
            wait_ms = draw_cat(manager, canvas, scan_status, now_ms);
            manager->status = CAT_STATUS_SCANNING_WIFI;
            return wait_ms;
        }
        if (manager->screen == SCREEN_WIFI_RESULTS) {
            status_screen_draw_wifi_results(canvas, &snapshot->wifi);
            manager->animating = false;
            manager->status = "RESULTS";
            wait_ms = phase_wait_ms(manager, now_ms, SCREEN_WIFI_RESULTS_MS);
            return min_u32(wait_ms == 0 ? 1 : wait_ms, SCREEN_MAX_WAIT_MS);
        }
        if (manager->screen == SCREEN_WIFI_FAILED) {
            status_screen_draw_scan_failed(canvas);
            manager->animating = false;
            manager->status = "SCAN FAILED";
            wait_ms = phase_wait_ms(manager, now_ms, SCREEN_WIFI_FAILED_MS);
            return min_u32(wait_ms == 0 ? 1 : wait_ms, SCREEN_MAX_WAIT_MS);
        }
    }

    return draw_dashboard(manager, canvas, snapshot, now_ms);
}
