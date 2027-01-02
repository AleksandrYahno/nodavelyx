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

static void check_header_rule(const oled_canvas_t *c)
{
    CHECK(oled_canvas_header_height(c) == OLED_UI_HEADER_HEIGHT);
    CHECK(oled_canvas_get(c, 0, OLED_UI_HEADER_RULE_Y));
    CHECK(oled_canvas_get(c, 127, OLED_UI_HEADER_RULE_Y));
}

static int glyph_span(const oled_canvas_t *c, int x0, int x1, int y0, int y1)
{
    int min_y = y1;
    int max_y = y0 - 1;
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            if (oled_canvas_get(c, x, y)) {
                if (y < min_y) {
                    min_y = y;
                }
                if (y > max_y) {
                    max_y = y;
                }
            }
        }
    }
    return max_y >= min_y ? max_y - min_y + 1 : 0;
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
        CHECK(cat_animation_draw(&g_canvas, i, NULL));
        int n = lit(&g_canvas);
        CHECK(n > 80 && n < 700);
        check_header_rule(&g_canvas);
        for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 128; x++) {
                if (!oled_canvas_get(&g_canvas, x, y)) {
                    continue;
                }
                CHECK(y < OLED_UI_HEADER_HEIGHT ||
                      (y >= CAT_ART_Y && y < CAT_ART_Y + CAT_ART_HEIGHT) ||
                      (y >= CAT_STATUS_Y && y < CAT_STATUS_Y + OLED_FONT_HEIGHT) ||
                      (y >= CAT_ACTIVITY_Y && y < CAT_ACTIVITY_Y + CAT_ACTIVITY_HEIGHT));
                if (y >= CAT_ART_Y && y < CAT_ART_Y + CAT_ART_HEIGHT) {
                    CHECK(x >= CAT_ART_X && x < CAT_ART_X + CAT_ART_WIDTH);
                }
            }
        }
        CHECK(cat_animation_draw(&g_other, (i + 1) % CAT_ANIMATION_FRAMES, NULL));
        int d = diff(&g_canvas, &g_other);
        CHECK(d > 0 && d < 400);
    }
    g_other = g_canvas;
    CHECK(!cat_animation_draw(&g_canvas, CAT_ANIMATION_FRAMES, NULL));
    CHECK(!cat_animation_draw(&g_canvas, 1000, CAT_STATUS_LOADING));
    CHECK(same(&g_canvas, &g_other));
    CHECK(!cat_animation_draw(NULL, 0, NULL));
    oled_canvas_init(&g_other, 128, 32);
    CHECK(!cat_animation_supported(&g_other) && !cat_animation_draw(&g_other, 0, NULL));
    CHECK(!cat_animation_draw_compact(&g_other, 0, 0, 0));
    CHECK(lit(&g_other) == 0);
}

static void test_cat_status_text(void)
{
    oled_canvas_init(&g_canvas, 128, 64);
    oled_canvas_init(&g_other, 128, 64);
    CHECK(cat_animation_draw(&g_canvas, 0, CAT_STATUS_BOOTING));
    CHECK(cat_animation_draw(&g_other, 0, CAT_STATUS_SCANNING_WIFI));
    CHECK(!same(&g_canvas, &g_other));
    CHECK(cat_animation_draw(&g_other, 0, "SCANNING WI-FI..."));
    CHECK(!same(&g_canvas, &g_other));
    CHECK(lit(&g_other) > 80);
    check_header_rule(&g_canvas);
    check_header_rule(&g_other);
    CHECK(glyph_span(&g_canvas, 0, 128, CAT_STATUS_Y, CAT_STATUS_Y + 8) == OLED_FONT_HEIGHT);
    CHECK(glyph_span(&g_canvas, 0, 128, OLED_UI_HEADER_TEXT_Y, OLED_UI_HEADER_TEXT_Y + 8) == OLED_FONT_HEIGHT);

    oled_canvas_clear(&g_canvas);
    CHECK(cat_animation_draw_compact(&g_canvas, 8, 20, 0));
    CHECK(lit(&g_canvas) > 10 && lit(&g_canvas) < 160);
    CHECK(!cat_animation_draw_compact(&g_canvas, 120, 60, 0));
    oled_canvas_clear(&g_canvas);
    CHECK(cat_animation_draw_inline(&g_canvas, SCREEN_INLINE_CAT_X, SCREEN_INLINE_CAT_Y, 0));
    CHECK(lit(&g_canvas) > 8 && lit(&g_canvas) < 80);
}

static screen_snapshot_t snapshot_ok(int32_t temp)
{
    screen_snapshot_t s = {.has_climate = true, .has_light = true};
    s.climate = (sensor_state_t){.name = "dht0", .polled = true, .status = SENSOR_OK,
                                 .reading = {.count = 2, .measurements = {{SENSOR_QUANTITY_TEMPERATURE, temp},
                                                                          {SENSOR_QUANTITY_HUMIDITY, 400}}}};
    s.light = (sensor_state_t){.name = "light0", .polled = true, .status = SENSOR_OK,
                               .reading = {.count = 1, .measurements = {{SENSOR_QUANTITY_DIGITAL_LEVEL, 0}}}};
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 9;
    return s;
}

static screen_snapshot_t snapshot_waiting(void)
{
    screen_snapshot_t s = {.has_climate = true, .has_light = true};
    s.climate = (sensor_state_t){.name = "dht0", .status = SENSOR_ERR_NOT_READY};
    s.light = (sensor_state_t){.name = "light0", .status = SENSOR_ERR_NOT_READY};
    return s;
}

static screen_snapshot_t snapshot_failed(uint32_t climate_failures, uint32_t light_failures)
{
    screen_snapshot_t s = snapshot_ok(200);
    if (climate_failures > 0) {
        s.climate.status = SENSOR_ERR_READ_FAILED;
        s.climate.consecutive_failures = climate_failures;
    }
    if (light_failures > 0) {
        s.light.status = SENSOR_ERR_READ_FAILED;
        s.light.consecutive_failures = light_failures;
    }
    return s;
}

static bool shows_dashboard(const screen_snapshot_t *s)
{
    oled_canvas_init(&g_other, g_canvas.width, g_canvas.height);
    status_screen_draw(&g_other, &s_cfg, s->has_climate ? &s->climate : NULL,
                       s->has_light ? &s->light : NULL, &s->wifi, &s->connection);
    return same(&g_canvas, &g_other);
}

static bool shows_loader(const char *status, unsigned frame)
{
    oled_canvas_init(&g_other, 128, 64);
    return cat_animation_draw(&g_other, frame, status) && same(&g_canvas, &g_other);
}

static void step_flush(screen_manager_t *m, const screen_snapshot_t *s, uint32_t now)
{
    screen_manager_step(m, &g_canvas, s, now);
    screen_manager_note_flush(m, now, true);
}

static void reach_dashboard(screen_manager_t *m, screen_snapshot_t *s, uint32_t origin)
{
    s->wifi.state = WIFI_DISCOVERY_COMPLETED;
    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(m, &s_cfg, origin);
    step_flush(m, s, origin);
    CHECK(m->screen == SCREEN_BOOTING);
    step_flush(m, s, origin + SCREEN_BOOT_MS);
    CHECK(m->screen == SCREEN_WIFI_RESULTS);
    step_flush(m, s, origin + SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS);
    CHECK(m->startup_complete);
    CHECK(m->screen == SCREEN_DASHBOARD || m->screen == SCREEN_LOADER);
}

static void test_startup_animation(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(215);
    uint32_t wait;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    wait = screen_manager_step(&m, &g_canvas, &s, 0);
    CHECK(m.screen == SCREEN_BOOTING);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_BOOTING) == 0);
    CHECK(shows_loader(CAT_STATUS_BOOTING, 0));
    CHECK(wait >= 1 && wait <= SCREEN_MAX_WAIT_MS);

    /* Duration is measured from the first successful flush, not from init. */
    screen_manager_step(&m, &g_canvas, &s, 500);
    CHECK(m.screen == SCREEN_BOOTING);
    screen_manager_note_flush(&m, 500, false);
    screen_manager_step(&m, &g_canvas, &s, 800);
    CHECK(m.screen == SCREEN_BOOTING);
    screen_manager_note_flush(&m, 800, true);

    /* Early sensor data must not skip the startup cat. */
    screen_manager_step(&m, &g_canvas, &s, 800 + SCREEN_BOOT_MS - 1);
    CHECK(m.screen == SCREEN_BOOTING);
    CHECK(shows_loader(CAT_STATUS_BOOTING, m.frame));

    screen_manager_step(&m, &g_canvas, &s, 800 + SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
}

static void test_wifi_scan_in_progress(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    s.wifi.state = WIFI_DISCOVERY_SCANNING;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_SCAN);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_SCANNING_WIFI) == 0);
    CHECK(m.screen != SCREEN_WIFI_RESULTS);

    /* Still running: stay on the scanning cat. */
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_SCAN_MIN_MS);
    CHECK(m.screen == SCREEN_WIFI_SCAN);

    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 2;
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_SCAN_MIN_MS + 100);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
}

static void test_wifi_complete_during_startup(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    s.wifi.state = WIFI_DISCOVERY_SCANNING;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 4;
    step_flush(&m, &s, 700);
    CHECK(m.screen == SCREEN_BOOTING);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
    CHECK(m.screen != SCREEN_WIFI_SCAN);
}

static void test_wifi_failure_and_timeout(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_waiting();
    s.wifi.state = WIFI_DISCOVERY_FAILED;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_FAILED);
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_FAILED_MS);
    CHECK(m.screen == SCREEN_LOADER || m.screen == SCREEN_DASHBOARD);

    s = snapshot_ok(200);
    s.wifi.state = WIFI_DISCOVERY_INITIALIZING;
    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_SCAN);
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_WAIT_MS);
    CHECK(m.screen == SCREEN_WIFI_FAILED);
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_WAIT_MS + SCREEN_WIFI_FAILED_MS);
    CHECK(m.screen == SCREEN_DASHBOARD);
}

static void test_zero_networks_and_results_duration(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    oled_canvas_t expected;

    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 0;
    s.wifi.top_count = 0;
    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
    oled_canvas_init(&expected, 128, 64);
    status_screen_draw_wifi_results(&expected, &s.wifi);
    CHECK(same(&g_canvas, &expected));

    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS - 1);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
    step_flush(&m, &s, SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS);
    CHECK(m.screen == SCREEN_DASHBOARD);
    CHECK(shows_dashboard(&s));
}

static void test_normal_dashboard(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(215);
    uint32_t t;

    reach_dashboard(&m, &s, 0);
    t = SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS;
    while (t <= 40000) {
        uint32_t wait = screen_manager_step(&m, &g_canvas, &s, t);
        CHECK(wait >= 1 && wait <= SCREEN_MAX_WAIT_MS);
        CHECK(m.screen == SCREEN_DASHBOARD);
        CHECK(m.status == NULL);
        CHECK(shows_dashboard(&s));
        t += wait;
    }
}

static void test_no_periodic_cat(uint32_t origin)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    uint32_t ready = origin + SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS;

    reach_dashboard(&m, &s, origin);
    screen_manager_step(&m, &g_canvas, &s, ready + 15000);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));
    screen_manager_step(&m, &g_canvas, &s, ready + 20000);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));
    screen_manager_step(&m, &g_canvas, &s, ready + 35000);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));
}

static void test_read_failure_and_recovery(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    char temp[STATUS_SCREEN_TEXT_LEN];
    uint32_t ready = SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS;

    reach_dashboard(&m, &s, 0);
    CHECK(m.screen == SCREEN_DASHBOARD && shows_dashboard(&s));

    s = snapshot_failed(1, 0);
    screen_manager_step(&m, &g_canvas, &s, ready + 2000);
    CHECK(m.screen == SCREEN_DASHBOARD);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_RETRYING) == 0);
    CHECK(!shows_dashboard(&s));
    status_screen_value(&s.climate, SENSOR_QUANTITY_TEMPERATURE, temp, sizeof(temp));
    CHECK(strcmp(temp, "--") == 0);
    status_screen_light(&s.light, s_cfg.light_dark_level, temp, sizeof(temp));
    CHECK(strcmp(temp, "BRIGHT") == 0);

    s = snapshot_failed(SCREEN_UNAVAILABLE_FAILURES, 0);
    screen_manager_step(&m, &g_canvas, &s, ready + 12000);
    CHECK(m.screen == SCREEN_DASHBOARD);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_UNAVAILABLE) == 0);
    status_screen_light(&s.light, s_cfg.light_dark_level, temp, sizeof(temp));
    CHECK(strcmp(temp, "BRIGHT") == 0);

    s = snapshot_ok(230);
    screen_manager_step(&m, &g_canvas, &s, ready + 14000);
    CHECK(m.screen == SCREEN_DASHBOARD);
    CHECK(m.status == NULL);
    CHECK(shows_dashboard(&s));
    status_screen_value(&s.climate, SENSOR_QUANTITY_TEMPERATURE, temp, sizeof(temp));
    CHECK(strcmp(temp, "23.0C") == 0);
}

static void test_all_unavailable(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_failed(2, 2);
    uint32_t ready = SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS;

    s = snapshot_ok(200);
    reach_dashboard(&m, &s, 0);
    s = snapshot_failed(2, 2);
    screen_manager_step(&m, &g_canvas, &s, ready + 100);
    CHECK(m.screen == SCREEN_LOADER);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_RETRYING) == 0);
    CHECK(shows_loader(CAT_STATUS_RETRYING, m.frame));

    s = snapshot_failed(SCREEN_UNAVAILABLE_FAILURES, SCREEN_UNAVAILABLE_FAILURES);
    screen_manager_step(&m, &g_canvas, &s, ready + 4000);
    CHECK(m.screen == SCREEN_LOADER);
    CHECK(m.status != NULL && strcmp(m.status, CAT_STATUS_UNAVAILABLE) == 0);
    CHECK(shows_loader(CAT_STATUS_UNAVAILABLE, m.frame));
}

static void test_partial_availability(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    oled_canvas_t expected;
    uint32_t ready = SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS;

    reach_dashboard(&m, &s, 0);
    s.light.polled = false;
    s.light.status = SENSOR_ERR_NOT_READY;
    screen_manager_step(&m, &g_canvas, &s, ready + 100);
    CHECK(m.screen == SCREEN_DASHBOARD);
    CHECK(m.status == NULL);
    CHECK(shows_dashboard(&s));

    s = snapshot_failed(1, 0);
    screen_manager_step(&m, &g_canvas, &s, ready + 500);
    oled_canvas_init(&expected, 128, 64);
    status_screen_draw_recovery(&expected, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection,
                                CAT_STATUS_RETRYING, m.frame);
    CHECK(cat_animation_draw_inline(&expected, SCREEN_INLINE_CAT_X, SCREEN_INLINE_CAT_Y, m.frame));
    CHECK(same(&g_canvas, &expected));
    check_header_rule(&g_canvas);
}

static void test_dashboard_layout_boundaries(void)
{
    screen_snapshot_t s = snapshot_ok(-200);
    int lit_count = 0;

    s.climate.reading.measurements[1].value = 1000;
    oled_canvas_init(&g_canvas, 128, 64);
    status_screen_draw(&g_canvas, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    check_header_rule(&g_canvas);
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 128; x++) {
            if (oled_canvas_get(&g_canvas, x, y)) {
                lit_count++;
                if (y != OLED_UI_HEADER_RULE_Y) {
                    CHECK(x > 1 && x < 126 && y < 63);
                }
            }
        }
    }
    CHECK(lit_count > 80);
    CHECK(glyph_span(&g_canvas, 70, 124, STATUS_DASH_TEMP_Y, STATUS_DASH_TEMP_Y + 8) == OLED_FONT_HEIGHT);
    CHECK(glyph_span(&g_canvas, 70, 124, STATUS_DASH_HUM_Y, STATUS_DASH_HUM_Y + 8) == OLED_FONT_HEIGHT);
    CHECK(strcmp(wifi_connection_label(&s.connection), "OFFLINE") == 0);

    char scan[STATUS_SCREEN_TEXT_LEN];
    status_screen_scan_label(NULL, scan, sizeof(scan));
    CHECK(strcmp(scan, "--") == 0);
    s.wifi.state = WIFI_DISCOVERY_SCANNING;
    status_screen_scan_label(&s.wifi, scan, sizeof(scan));
    CHECK(strcmp(scan, "--") == 0);
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 65535;
    status_screen_scan_label(&s.wifi, scan, sizeof(scan));
    CHECK(strcmp(scan, "65535 AP") == 0);
    status_screen_draw_wifi_results(&g_canvas, &s.wifi);
    check_header_rule(&g_canvas);
}

static void test_wifi_results_layout(void)
{
    wifi_discovery_snapshot_t wifi = {0};
    int lit_count = 0;

    wifi.state = WIFI_DISCOVERY_COMPLETED;
    wifi.ap_count = 3;
    wifi.top_count = 3;
    wifi.top[0] = (wifi_discovery_ap_t){.ssid = "LONGNETWORKNAMEHERE", .rssi = -57};
    wifi.top[1] = (wifi_discovery_ap_t){.ssid = "", .rssi = -68};
    wifi.top[2] = (wifi_discovery_ap_t){.ssid = "CAFE?NET", .rssi = -80};

    oled_canvas_init(&g_canvas, 128, 64);
    status_screen_draw_wifi_results(&g_canvas, &wifi);
    check_header_rule(&g_canvas);
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 128; x++) {
            if (oled_canvas_get(&g_canvas, x, y)) {
                lit_count++;
                CHECK(y < 63);
            }
        }
    }
    CHECK(lit_count > 40);

    wifi.ap_count = 0;
    wifi.top_count = 0;
    status_screen_draw_wifi_results(&g_canvas, &wifi);
    check_header_rule(&g_canvas);

    status_screen_draw_scan_failed(&g_canvas);
    check_header_rule(&g_canvas);
    CHECK(glyph_span(&g_canvas, 0, 128, 16, 64) == OLED_FONT_HEIGHT);
}

static void test_connection_states(void)
{
    wifi_connection_snapshot_t connection = {0};
    oled_canvas_t offline;
    oled_canvas_t online;
    screen_snapshot_t s = snapshot_ok(249);

    CHECK(strcmp(wifi_connection_label(NULL), "OFFLINE") == 0);
    CHECK(strcmp(wifi_connection_label(&connection), "OFFLINE") == 0);
    connection.state = WIFI_CONNECTION_CONNECTING;
    CHECK(strcmp(wifi_connection_label(&connection), "LINKING") == 0);
    connection.state = WIFI_CONNECTION_CONNECTED;
    connection.rssi = -50;
    connection.rssi_valid = true;
    CHECK(strcmp(wifi_connection_label(&connection), "ONLINE") == 0);
    CHECK(wifi_connection_signal_bars(-50) == 4);
    connection.state = WIFI_CONNECTION_CONNECTION_LOST;
    CHECK(strcmp(wifi_connection_label(&connection), "LOST") == 0);

    oled_canvas_init(&offline, 128, 64);
    oled_canvas_init(&online, 128, 64);
    status_screen_draw(&offline, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    s.connection.state = WIFI_CONNECTION_CONNECTED;
    s.connection.rssi = -48;
    s.connection.rssi_valid = true;
    status_screen_draw(&online, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    CHECK(!same(&offline, &online));
    CHECK(strcmp(wifi_connection_label(&s.connection), "ONLINE") == 0);

    s.connection.state = WIFI_CONNECTION_DISCONNECTED;
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 9;
    status_screen_draw(&offline, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    CHECK(strcmp(wifi_connection_label(&s.connection), "OFFLINE") == 0);
    /* A completed scan is not a connection. */
    CHECK(s.connection.state == WIFI_CONNECTION_DISCONNECTED);

    oled_canvas_t scanning;
    oled_canvas_t linking;
    oled_canvas_t lost;

    oled_canvas_init(&scanning, 128, 64);
    oled_canvas_init(&linking, 128, 64);
    oled_canvas_init(&lost, 128, 64);
    s.wifi.state = WIFI_DISCOVERY_SCANNING;
    status_screen_draw(&scanning, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    CHECK(!same(&offline, &scanning));
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.connection.state = WIFI_CONNECTION_CONNECTING;
    status_screen_draw(&linking, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    CHECK(!same(&offline, &linking));
    CHECK(strcmp(wifi_connection_label(&s.connection), "LINKING") == 0);
    s.connection.state = WIFI_CONNECTION_CONNECTION_LOST;
    status_screen_draw(&lost, &s_cfg, &s.climate, &s.light, &s.wifi, &s.connection);
    CHECK(!same(&offline, &lost));
    CHECK(!same(&online, &lost));

    oled_canvas_clear(&g_canvas);
    status_screen_draw_wifi_icon(&g_canvas, 4, 4, &s.connection, WIFI_DISCOVERY_COMPLETED, 0);
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 128; x++) {
            if (oled_canvas_get(&g_canvas, x, y)) {
                CHECK(x >= 4 && x < 4 + STATUS_ICON_WIFI_W);
                CHECK(y >= 4 && y < 4 + STATUS_ICON_WIFI_H);
            }
        }
    }
}

static void check_complete_rows(const oled_canvas_t *c, int row0, int step, int rows)
{
    int i;
    for (i = 0; i < rows; i++) {
        int y = row0 + i * step;
        CHECK(y + OLED_FONT_HEIGHT <= c->height);
        CHECK(glyph_span(c, 0, c->width, y, y + OLED_FONT_HEIGHT) == OLED_FONT_HEIGHT);
    }
}

static void test_flush_timing_and_fallback(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    s.wifi.state = WIFI_DISCOVERY_COMPLETED;
    s.wifi.ap_count = 2;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    screen_manager_step(&m, &g_canvas, &s, 0);
    screen_manager_note_flush(&m, 40, false);
    screen_manager_step(&m, &g_canvas, &s, 40 + SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_BOOTING);
    CHECK(!m.boot_frame_seen);

    screen_manager_note_flush(&m, 120, true);
    screen_manager_step(&m, &g_canvas, &s, 120 + SCREEN_BOOT_MS - 1);
    CHECK(m.screen == SCREEN_BOOTING);
    screen_manager_step(&m, &g_canvas, &s, 120 + SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);

    /* Results duration starts only after a successful flush of that screen. */
    screen_manager_note_flush(&m, 120 + SCREEN_BOOT_MS + 30, false);
    screen_manager_step(&m, &g_canvas, &s, 120 + SCREEN_BOOT_MS + SCREEN_WIFI_RESULTS_MS);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
    screen_manager_note_flush(&m, 120 + SCREEN_BOOT_MS + 80, true);
    screen_manager_step(&m, &g_canvas, &s, 120 + SCREEN_BOOT_MS + 80 + SCREEN_WIFI_RESULTS_MS - 1);
    CHECK(m.screen == SCREEN_WIFI_RESULTS);
    screen_manager_step(&m, &g_canvas, &s, 120 + SCREEN_BOOT_MS + 80 + SCREEN_WIFI_RESULTS_MS);
    CHECK(m.startup_complete);

    s = snapshot_waiting();
    s.wifi.state = WIFI_DISCOVERY_SCANNING;
    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    screen_manager_step(&m, &g_canvas, &s, 0);
    screen_manager_note_flush(&m, 0, false);
    screen_manager_step(&m, &g_canvas, &s, SCREEN_OLED_FALLBACK_MS - 1);
    CHECK(m.screen == SCREEN_BOOTING);
    screen_manager_step(&m, &g_canvas, &s, SCREEN_OLED_FALLBACK_MS);
    CHECK(m.screen == SCREEN_WIFI_SCAN);
    screen_manager_step(&m, &g_canvas, &s, SCREEN_WIFI_WAIT_MS);
    CHECK(m.screen == SCREEN_WIFI_FAILED);
    screen_manager_step(&m, &g_canvas, &s, SCREEN_WIFI_WAIT_MS + SCREEN_OLED_FALLBACK_MS);
    CHECK(m.startup_complete);
}

static void test_scan_timeout_from_boot_frame(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_ok(200);
    s.wifi.state = WIFI_DISCOVERY_SCANNING;

    oled_canvas_init(&g_canvas, 128, 64);
    screen_manager_init(&m, &s_cfg, 0);
    step_flush(&m, &s, 0);
    step_flush(&m, &s, SCREEN_BOOT_MS);
    CHECK(m.screen == SCREEN_WIFI_SCAN);
    step_flush(&m, &s, SCREEN_WIFI_WAIT_MS - 1);
    CHECK(m.screen == SCREEN_WIFI_SCAN);
    step_flush(&m, &s, SCREEN_WIFI_WAIT_MS);
    CHECK(m.screen == SCREEN_WIFI_FAILED);
}

static void test_small_panel(void)
{
    screen_manager_t m;
    screen_snapshot_t s = snapshot_waiting();
    oled_canvas_init(&g_canvas, 128, 32);
    screen_manager_init(&m, &s_cfg, 0);
    uint32_t wait = screen_manager_step(&m, &g_canvas, &s, 0);
    CHECK(m.screen == SCREEN_BOOTING);
    CHECK(wait >= 1 && wait <= SCREEN_MAX_WAIT_MS);
}

static void test_small_panel_wifi_results(void)
{
    wifi_discovery_snapshot_t wifi = {0};
    int y;

    oled_canvas_init(&g_canvas, 128, 32);
    wifi.state = WIFI_DISCOVERY_COMPLETED;
    status_screen_draw_wifi_results(&g_canvas, &wifi);
    CHECK(lit(&g_canvas) > 10);
    CHECK(glyph_span(&g_canvas, 0, 128, 20, 27) == OLED_FONT_HEIGHT);
    for (y = 0; y < 32; y++) {
        int x;
        for (x = 0; x < 128; x++) {
            if (oled_canvas_get(&g_canvas, x, y)) {
                CHECK(y < 32);
            }
        }
    }

    wifi.ap_count = 1;
    wifi.top_count = 1;
    wifi.top[0] = (wifi_discovery_ap_t){.ssid = "LAB", .rssi = -42};
    status_screen_draw_wifi_results(&g_canvas, &wifi);
    check_complete_rows(&g_canvas, STATUS_WIFI_COMPACT_ROW0_Y, STATUS_WIFI_COMPACT_ROW_STEP, 1);
    CHECK(glyph_span(&g_canvas, 0, 128, STATUS_WIFI_COMPACT_ROW0_Y + STATUS_WIFI_COMPACT_ROW_STEP,
                     32) == 0);

    wifi.ap_count = 5;
    wifi.top_count = 3;
    wifi.top[0] = (wifi_discovery_ap_t){.ssid = "LAB", .rssi = -42};
    wifi.top[1] = (wifi_discovery_ap_t){.ssid = "HIDDEN", .rssi = -60};
    wifi.top[2] = (wifi_discovery_ap_t){.ssid = "NET", .rssi = -70};
    status_screen_draw_wifi_results(&g_canvas, &wifi);
    check_complete_rows(&g_canvas, STATUS_WIFI_COMPACT_ROW0_Y, STATUS_WIFI_COMPACT_ROW_STEP, 2);
    CHECK(STATUS_WIFI_COMPACT_ROW0_Y + 2 * STATUS_WIFI_COMPACT_ROW_STEP + OLED_FONT_HEIGHT > 32);
    for (y = 0; y < 32; y++) {
        int x;
        for (x = 0; x < 128; x++) {
            if (oled_canvas_get(&g_canvas, x, y)) {
                CHECK(y < 32);
            }
        }
    }
}

int main(void)
{
    test_cat_timing();
    test_cat_frames();
    test_cat_status_text();
    test_startup_animation();
    test_wifi_scan_in_progress();
    test_wifi_complete_during_startup();
    test_wifi_failure_and_timeout();
    test_zero_networks_and_results_duration();
    test_normal_dashboard();
    test_no_periodic_cat(0);
    test_no_periodic_cat(UINT32_MAX - 17000);
    test_read_failure_and_recovery();
    test_all_unavailable();
    test_partial_availability();
    test_dashboard_layout_boundaries();
    test_wifi_results_layout();
    test_connection_states();
    test_flush_timing_and_fallback();
    test_scan_timeout_from_boot_frame();
    test_small_panel();
    test_small_panel_wifi_results();
    return check_result("screen and animation");
}
