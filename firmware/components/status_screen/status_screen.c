#include "status_screen.h"

#include <stdio.h>
#include <string.h>

static const char *const s_wifi_idle[STATUS_ICON_WIFI_H] = {
    "...........",
    "..#######..",
    ".#.......#.",
    "...........",
    "...#####...",
    "..#.....#..",
    "...........",
    ".....#.....",
    "...........",
};

static const char *const s_wifi_off[STATUS_ICON_WIFI_H] = {
    ".........#.",
    "..#######..",
    ".#.....#.#.",
    "......#....",
    "...#####...",
    "..#..#..#..",
    "....#......",
    "...#.#.....",
    "..#........",
};

static const char *const s_wifi_lost[STATUS_ICON_WIFI_H] = {
    ".....#.....",
    "....###....",
    "...#.#.#...",
    "...#.#.#...",
    "..#..#..#..",
    "..#.....#..",
    ".#...#...#.",
    ".#########.",
    "...........",
};

static bool lookup(const sensor_state_t *state, sensor_quantity_t quantity, int32_t *value, char *buf, size_t size)
{
    if (state == NULL) {
        snprintf(buf, size, "N/A");
    } else if (!state->polled) {
        snprintf(buf, size, "--");
    } else if (state->status != SENSOR_OK || !sensor_reading_find(&state->reading, quantity, value)) {
        snprintf(buf, size, "--");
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

void status_screen_scan_label(const wifi_discovery_snapshot_t *wifi, char *buf, size_t size)
{
    if (buf == NULL || size == 0) {
        return;
    }
    if (wifi != NULL && wifi->state == WIFI_DISCOVERY_COMPLETED) {
        snprintf(buf, size, "%u AP", (unsigned)wifi->ap_count);
        return;
    }
    snprintf(buf, size, "--");
}

static void draw_right(oled_canvas_t *canvas, int y, int right, const char *text)
{
    int x = right - oled_canvas_text_width(1, text);
    if (x < STATUS_SCREEN_MARGIN) {
        x = STATUS_SCREEN_MARGIN;
    }
    oled_canvas_text(canvas, x, y, 1, text);
}

static void format_climate_display(const char *raw, char *out, size_t size)
{
    size_t len;

    if (raw == NULL || out == NULL || size == 0) {
        return;
    }
    len = strlen(raw);
    if (len >= 2 && (raw[len - 1] == 'C' || raw[len - 1] == '%') && size > len + 1) {
        memcpy(out, raw, len - 1);
        out[len - 1] = ' ';
        out[len] = raw[len - 1];
        out[len + 1] = '\0';
        return;
    }
    snprintf(out, size, "%s", raw);
}

static void draw_bitmap(oled_canvas_t *canvas, int x, int y, int width, int height, const char *const *rows)
{
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            if (rows[row][col] == '#') {
                oled_canvas_set(canvas, x + col, y + row);
            }
        }
    }
}

static void draw_wifi_arcs(oled_canvas_t *canvas, int x, int y, unsigned lit_arcs)
{
    int start_row = 7;

    if (lit_arcs >= 3) {
        start_row = 1;
    } else if (lit_arcs == 2) {
        start_row = 4;
    }
    for (int row = start_row; row < STATUS_ICON_WIFI_H; row++) {
        for (int col = 0; col < STATUS_ICON_WIFI_W; col++) {
            if (s_wifi_idle[row][col] == '#') {
                oled_canvas_set(canvas, x + col, y + row);
            }
        }
    }
}

void status_screen_draw_header(oled_canvas_t *canvas, const char *left, const char *right)
{
    int header_h = oled_canvas_header_height(canvas);
    int text_y = header_h > 0 ? OLED_UI_HEADER_TEXT_Y : 3;

    if (left != NULL) {
        oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, text_y, 1, left);
    }
    if (right != NULL) {
        draw_right(canvas, text_y, canvas->width - STATUS_SCREEN_MARGIN, right);
    }
    if (header_h > 0) {
        oled_canvas_hline(canvas, 0, OLED_UI_HEADER_RULE_Y, canvas->width);
    }
}

void status_screen_draw_signal_bars(oled_canvas_t *canvas, int x, int y, unsigned bars)
{
    static const int heights[4] = {2, 3, 5, 7};

    if (bars > 4) {
        bars = 4;
    }
    for (unsigned i = 0; i < 4; i++) {
        int h = heights[i];
        int bx = x + (int)i * 2;
        int by = y + STATUS_ICON_BARS_H - h;
        if (i < bars) {
            oled_canvas_set(canvas, bx, by);
            oled_canvas_set(canvas, bx, by + h - 1);
            for (int yy = by; yy < by + h; yy++) {
                oled_canvas_set(canvas, bx, yy);
            }
        } else {
            oled_canvas_set(canvas, bx, y + STATUS_ICON_BARS_H - 1);
        }
    }
}

void status_screen_draw_wifi_icon(oled_canvas_t *canvas, int x, int y,
                                  const wifi_connection_snapshot_t *connection,
                                  wifi_discovery_state_t discovery, unsigned frame)
{
    wifi_connection_state_t state = WIFI_CONNECTION_DISCONNECTED;
    unsigned bars;

    if (connection != NULL) {
        state = connection->state;
    }

    if (discovery == WIFI_DISCOVERY_SCANNING || discovery == WIFI_DISCOVERY_INITIALIZING) {
        draw_wifi_arcs(canvas, x, y, (frame % 3) + 1);
        return;
    }
    if (state == WIFI_CONNECTION_CONNECTING) {
        draw_wifi_arcs(canvas, x, y, (frame % 2) == 0 ? 2u : 3u);
        return;
    }
    if (state == WIFI_CONNECTION_CONNECTED) {
        bars = (connection != NULL && connection->rssi_valid) ? wifi_connection_signal_bars(connection->rssi) : 0;
        status_screen_draw_signal_bars(canvas, x + 1, y + 1, bars);
        return;
    }
    if (state == WIFI_CONNECTION_CONNECTION_LOST) {
        draw_bitmap(canvas, x, y, STATUS_ICON_WIFI_W, STATUS_ICON_WIFI_H, s_wifi_lost);
        return;
    }
    draw_bitmap(canvas, x, y, STATUS_ICON_WIFI_W, STATUS_ICON_WIFI_H, s_wifi_off);
}

static void draw_metric_row(oled_canvas_t *canvas, int y, const char *label, const char *value)
{
    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, y, 1, label);
    draw_right(canvas, y, canvas->width - STATUS_SCREEN_MARGIN, value);
}

static void finish_screen(oled_canvas_t *canvas, const status_screen_config_t *config)
{
    if (config != NULL && config->show_border) {
        oled_canvas_border(canvas);
    }
}

static void draw_dashboard_64(oled_canvas_t *canvas, const status_screen_config_t *config,
                              const sensor_state_t *climate, const sensor_state_t *light,
                              const wifi_discovery_snapshot_t *wifi,
                              const wifi_connection_snapshot_t *connection, const char *recovery_status,
                              unsigned recovery_frame)
{
    char temp_raw[STATUS_SCREEN_TEXT_LEN];
    char hum_raw[STATUS_SCREEN_TEXT_LEN];
    char temp[STATUS_SCREEN_TEXT_LEN];
    char hum[STATUS_SCREEN_TEXT_LEN];
    char lvl[STATUS_SCREEN_TEXT_LEN];
    char scan[STATUS_SCREEN_TEXT_LEN];
    const char *link = wifi_connection_label(connection);
    int icon_x = canvas->width - STATUS_SCREEN_MARGIN - STATUS_ICON_WIFI_W;
    int text_right = icon_x - 3;
    wifi_discovery_state_t discovery = wifi != NULL ? wifi->state : WIFI_DISCOVERY_IDLE;

    status_screen_value(climate, SENSOR_QUANTITY_TEMPERATURE, temp_raw, sizeof(temp_raw));
    status_screen_value(climate, SENSOR_QUANTITY_HUMIDITY, hum_raw, sizeof(hum_raw));
    format_climate_display(temp_raw, temp, sizeof(temp));
    format_climate_display(hum_raw, hum, sizeof(hum));
    status_screen_light(light, config->light_dark_level, lvl, sizeof(lvl));
    status_screen_scan_label(wifi, scan, sizeof(scan));

    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, OLED_UI_HEADER_TEXT_Y, 1, "JARVIS");
    draw_right(canvas, OLED_UI_HEADER_TEXT_Y, text_right, link);
    status_screen_draw_wifi_icon(canvas, icon_x, OLED_UI_HEADER_TEXT_Y - 1, connection, discovery, recovery_frame);
    oled_canvas_hline(canvas, 0, OLED_UI_HEADER_RULE_Y, canvas->width);

    draw_metric_row(canvas, STATUS_DASH_TEMP_Y, "TEMP", temp);
    draw_metric_row(canvas, STATUS_DASH_HUM_Y, "HUMIDITY", hum);
    draw_metric_row(canvas, STATUS_DASH_LIGHT_Y, "LIGHT", lvl);
    oled_canvas_hline(canvas, STATUS_SCREEN_MARGIN, STATUS_DASH_FOOTER_RULE_Y,
                      canvas->width - 2 * STATUS_SCREEN_MARGIN);

    if (recovery_status != NULL && recovery_status[0] != '\0') {
        const char *label = recovery_status;
        if (recovery_status[0] == 'R') {
            label = "RETRYING";
        } else if (recovery_status[0] == 'U') {
            label = "UNAVAILABLE";
        }
        oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, STATUS_DASH_FOOTER_Y, 1, label);
    } else {
        oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, STATUS_DASH_FOOTER_Y, 1, "LAST SCAN");
        draw_right(canvas, STATUS_DASH_FOOTER_Y, canvas->width - STATUS_SCREEN_MARGIN, scan);
    }
}

static void draw_dashboard_small(oled_canvas_t *canvas, const status_screen_config_t *config,
                                 const sensor_state_t *climate, const sensor_state_t *light)
{
    char temp[STATUS_SCREEN_TEXT_LEN];
    char hum[STATUS_SCREEN_TEXT_LEN];
    char lvl[STATUS_SCREEN_TEXT_LEN];

    status_screen_value(climate, SENSOR_QUANTITY_TEMPERATURE, temp, sizeof(temp));
    status_screen_value(climate, SENSOR_QUANTITY_HUMIDITY, hum, sizeof(hum));
    status_screen_light(light, config->light_dark_level, lvl, sizeof(lvl));

    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, 3, 1, "TEMP");
    oled_canvas_text(canvas, 40, 3, 1, temp);
    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, 12, 1, "HUMID");
    oled_canvas_text(canvas, 40, 12, 1, hum);
    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, 21, 1, "LIGHT");
    oled_canvas_text(canvas, 40, 21, 1, lvl);
}

void status_screen_draw(oled_canvas_t *canvas, const status_screen_config_t *config,
                        const sensor_state_t *climate, const sensor_state_t *light,
                        const wifi_discovery_snapshot_t *wifi,
                        const wifi_connection_snapshot_t *connection)
{
    status_screen_draw_recovery(canvas, config, climate, light, wifi, connection, NULL, 0);
}

void status_screen_draw_recovery(oled_canvas_t *canvas, const status_screen_config_t *config,
                                 const sensor_state_t *climate, const sensor_state_t *light,
                                 const wifi_discovery_snapshot_t *wifi,
                                 const wifi_connection_snapshot_t *connection,
                                 const char *recovery_status, unsigned recovery_frame)
{
    oled_canvas_clear(canvas);
    if (canvas->height >= 64) {
        draw_dashboard_64(canvas, config, climate, light, wifi, connection, recovery_status, recovery_frame);
    } else {
        draw_dashboard_small(canvas, config, climate, light);
    }
    finish_screen(canvas, config);
}

static size_t ssid_chars_for_width(int pixel_width)
{
    if (pixel_width < OLED_FONT_ADVANCE) {
        return 0;
    }
    return (size_t)(pixel_width / OLED_FONT_ADVANCE);
}

void status_screen_draw_wifi_results(oled_canvas_t *canvas, const wifi_discovery_snapshot_t *wifi)
{
    char found[16];
    char ssid[WIFI_DISCOVERY_SSID_MAX + 1];
    uint16_t ap_count = wifi != NULL ? wifi->ap_count : 0;
    uint8_t shown = wifi != NULL ? wifi->top_count : 0;
    int header_y = canvas->height >= 64 ? OLED_UI_HEADER_TEXT_Y : 3;
    int row0 = canvas->height >= 64 ? STATUS_WIFI_ROW0_Y : STATUS_WIFI_COMPACT_ROW0_Y;
    int row_step = canvas->height >= 64 ? STATUS_WIFI_ROW_STEP : STATUS_WIFI_COMPACT_ROW_STEP;
    uint8_t max_rows = 0;

    oled_canvas_clear(canvas);
    oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, header_y, 1, "WI-FI");
    snprintf(found, sizeof(found), "%u FOUND", (unsigned)ap_count);
    draw_right(canvas, header_y, canvas->width - STATUS_SCREEN_MARGIN, found);
    if (canvas->height >= 64) {
        oled_canvas_hline(canvas, 0, OLED_UI_HEADER_RULE_Y, canvas->width);
    }

    if (ap_count == 0 || wifi == NULL || shown == 0) {
        const char *empty = "NO NETWORKS";
        int x = (canvas->width - oled_canvas_text_width(1, empty)) / 2;
        int y = canvas->height >= 64 ? 36 : 20;
        oled_canvas_text(canvas, x, y, 1, empty);
        return;
    }

    if (shown > WIFI_DISCOVERY_TOP_APS) {
        shown = WIFI_DISCOVERY_TOP_APS;
    }
    while (max_rows < shown && row0 + (int)max_rows * row_step + OLED_FONT_HEIGHT <= canvas->height) {
        max_rows++;
    }
    shown = max_rows;
    for (uint8_t i = 0; i < shown; i++) {
        char rssi[8];
        int y = row0 + (int)i * row_step;
        int rssi_w;
        int bars_w = STATUS_ICON_BARS_W + 3;
        int ssid_budget;
        size_t max_chars;
        unsigned bars;

        snprintf(rssi, sizeof(rssi), "%d", (int)wifi->top[i].rssi);
        rssi_w = oled_canvas_text_width(1, rssi);
        ssid_budget = canvas->width - 2 * STATUS_SCREEN_MARGIN - rssi_w - bars_w - OLED_FONT_ADVANCE;
        max_chars = ssid_chars_for_width(ssid_budget);
        if (max_chars > WIFI_DISCOVERY_SSID_MAX) {
            max_chars = WIFI_DISCOVERY_SSID_MAX;
        }
        wifi_discovery_format_ssid(ssid, sizeof(ssid), wifi->top[i].ssid, max_chars);
        oled_canvas_text(canvas, STATUS_SCREEN_MARGIN, y, 1, ssid);
        bars = wifi_connection_signal_bars(wifi->top[i].rssi);
        status_screen_draw_signal_bars(canvas, canvas->width - STATUS_SCREEN_MARGIN - rssi_w - 3 - STATUS_ICON_BARS_W,
                                       y, bars);
        draw_right(canvas, y, canvas->width - STATUS_SCREEN_MARGIN, rssi);
    }
}

void status_screen_draw_scan_failed(oled_canvas_t *canvas)
{
    const char *msg = "SCAN FAILED";
    int y = canvas->height >= 64 ? 36 : 12;
    int x = (canvas->width - oled_canvas_text_width(1, msg)) / 2;

    oled_canvas_clear(canvas);
    if (canvas->height >= 64) {
        status_screen_draw_header(canvas, "WI-FI", "FAILED");
    }
    oled_canvas_text(canvas, x, y, 1, msg);
}
