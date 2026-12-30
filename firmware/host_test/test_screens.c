#include <string.h>

#include "cat_animation.h"
#include "check.h"
#include "screen_manager.h"

static oled_canvas_t g_canvas, g_other;
static const status_screen_config_t s_cfg = {1, false};

static bool same(const oled_canvas_t *a, const oled_canvas_t *b)
{
    return memcmp(a->pixels, b->pixels, sizeof(a->pixels)) == 0;
}

static int lit(const oled_canvas_t *c)
{
    int n = 0;
    for (int y = 0; y < c->height; y++) {
        for (int x = 0; x < c->width; x++) {
            n += oled_canvas_get(c, x, y);
        }
    }
    return n;
}

static int diff(const oled_canvas_t *a, const oled_canvas_t *b)
{
    int n = 0;
    for (int y = 0; y < a->height; y++) {
        for (int x = 0; x < a->width; x++) {
            n += oled_canvas_get(a, x, y) != oled_canvas_get(b, x, y);
        }
    }
    return n;
}

static void test_cat_timing(void)
{
    const uint32_t f = CAT_ANIMATION_FRAME_MS;
    CHECK(CAT_ANIMATION_FRAMES >= 8 && CAT_ANIMATION_FRAMES <= 12);
    CHECK(f * 8 >= 1000 && f * 5 <= 1000);
    CHECK(cat_animation_frame_at(0) == 0);
    CHECK(cat_animation_frame_at(f - 1) == 0);
    CHECK(cat_animation_frame_at(f) == 1);
    CHECK(cat_animation_frame_at(f * CAT_ANIMATION_FRAMES - 1) == CAT_ANIMATION_FRAMES - 1);
    CHECK(cat_animation_frame_at(f * CAT_ANIMATION_FRAMES) == 0);
    CHECK(cat_animation_frame_at(UINT32_MAX) < CAT_ANIMATION_FRAMES);
    CHECK(cat_animation_ms_to_next(0) == f);
    CHECK(cat_animation_ms_to_next(f - 1) == 1);
    CHECK(cat_animation_ms_to_next(UINT32_MAX) >= 1);
}

static void test_cat_frames(void)
{
    oled_canvas_init(&g_canvas, 128, 64);
    oled_canvas_init(&g_other, 128, 64);
    for (unsigned i = 0; i < CAT_ANIMATION_FRAMES; i++) {
        memset(g_canvas.pixels, 0xFF, sizeof(g_canvas.pixels));
        CHECK(cat_animation_draw(&g_canvas, i));
        int n = lit(&g_canvas);
        CHECK(n > 500 && n < 3000);
        /* Artwork stays inside the panel edges. */
        for (int x = 0; x < 128; x++) {
            CHECK(!oled_canvas_get(&g_canvas, x, 0) && !oled_canvas_get(&g_canvas, x, 63));
        }
        for (int y = 0; y < 64; y++) {
            CHECK(!oled_canvas_get(&g_canvas, 0, y) && !oled_canvas_get(&g_canvas, 127, y));
        }
        /* Every transition, including the loop, moves without a large jump. */
        CHECK(cat_animation_draw(&g_other, (i + 1) % CAT_ANIMATION_FRAMES));
        int d = diff(&g_canvas, &g_other);
        CHECK(d > 0 && d < 1200);
    }
    g_other = g_canvas;
    CHECK(!cat_animation_draw(&g_canvas, CAT_ANIMATION_FRAMES));
    CHECK(!cat_animation_draw(&g_canvas, 1000));
    CHECK(same(&g_canvas, &g_other));
    CHECK(!cat_animation_draw(NULL, 0));
    oled_canvas_init(&g_other, 128, 32);
    CHECK(!cat_animation_supported(&g_other) && !cat_animation_draw(&g_other, 0));
    CHECK(lit(&g_other) == 0);
}

static screen_snapshot_t snapshot_with(int32_t temp)
{
    screen_snapshot_t s = {.has_climate = true, .has_light = true};
    s.climate = (sensor_state_t){.name = "dht0", .polled = true, .status = SENSOR_OK,
                                 .reading = {.count = 2, .measurements = {{SENSOR_QUANTITY_TEMPERATURE, temp},
                                                                          {SENSOR_QUANTITY_HUMIDITY, 400}}}};
    s.light = (sensor_state_t){.name = "light0", .polled = true, .status = SENSOR_OK,
                               .reading = {.count = 1, .measurements = {{SENSOR_QUANTITY_DIGITAL_LEVEL, 0}}}};
    return s;
}

static bool shows_dashboard(const screen_snapshot_t *s)
{
    oled_canvas_init(&g_other, g_canvas.width, g_canvas.height);
    status_screen_draw(&g_other, &s_cfg, &s->climate, &s->light);
    return same(&g_canvas, &g_other);
}

static void test_schedule(void)
{
    CHECK(screen_manager_screen_at(0) == SCREEN_DASHBOARD);
    CHECK(screen_manager_screen_at(14999) == SCREEN_DASHBOARD);
    CHECK(screen_manager_screen_at(15000) == SCREEN_CAT);
    CHECK(screen_manager_screen_at(19999) == SCREEN_CAT);
    CHECK(screen_manager_screen_at(20000) == SCREEN_DASHBOARD);
    CHECK(screen_manager_screen_at(35000) == SCREEN_CAT);
}

static void test_cycle(uint32_t origin)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_with(200);
    uint32_t t = 0;
    int transitions = 0, cat_frames = 0;
    screen_id_t prev = SCREEN_DASHBOARD;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, origin);
    while (t < 3 * SCREEN_CYCLE_MS) {
        uint32_t wait = screen_manager_step(&m, &g_canvas, &s, origin + t);
        CHECK(wait >= 1 && wait <= SCREEN_MAX_WAIT_MS);
        CHECK(m.screen == screen_manager_screen_at(t));
        if (m.screen != prev) {
            CHECK(t % SCREEN_CYCLE_MS == (m.screen == SCREEN_CAT ? SCREEN_DASHBOARD_MS : 0));
            transitions++;
            prev = m.screen;
        }
        if (m.screen == SCREEN_CAT) {
            CHECK(m.frame == cat_animation_frame_at(t % SCREEN_CYCLE_MS - SCREEN_DASHBOARD_MS));
            cat_frames++;
            /* New readings arrive during the animation. */
            s = snapshot_with(200 + (int32_t)(t / 100));
        } else {
            CHECK(shows_dashboard(&s));
        }
        t += wait;
    }
    CHECK(t == 3 * SCREEN_CYCLE_MS);
    CHECK(transitions == 5);
    CHECK(cat_frames == 3 * ((SCREEN_CAT_MS + CAT_ANIMATION_FRAME_MS - 1) / CAT_ANIMATION_FRAME_MS));
    screen_manager_step(&m, &g_canvas, &s, origin + t);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));

    /* A late wake-up lands on the right screen. */
    screen_manager_step(&m, &g_canvas, &s, origin + t + 5 * SCREEN_CYCLE_MS + 16000);
    CHECK(m.screen == SCREEN_CAT && m.frame == cat_animation_frame_at(1000));
}

static void test_small_panel(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_with(200);
    oled_canvas_init(&g_canvas, 128, 32);
    screen_manager_init(&m, &s_cfg, 0);
    uint32_t wait = screen_manager_step(&m, &g_canvas, &s, 16000);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));
    CHECK(wait >= 1 && wait <= SCREEN_MAX_WAIT_MS);
}

int main(void)
{
    test_cat_timing();
    test_cat_frames();
    test_schedule();
    test_cycle(0);
    test_cycle(UINT32_MAX - 17000);
    test_small_panel();
    return check_result("screen and animation");
}
