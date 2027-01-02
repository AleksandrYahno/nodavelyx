#include <string.h>

#include "board.h"
#include "check.h"
#include "sensor.h"
#include "status_screen.h"

static sensor_reading_t g_next;

static sensor_status_t fake_init(sensor_t *s) { (void)s; return SENSOR_OK; }
static sensor_status_t fake_read(sensor_t *s, sensor_reading_t *out) { (void)s; *out = g_next; return SENSOR_OK; }
static const sensor_ops_t s_ops = {fake_init, fake_read};

static bool fmt_is(sensor_quantity_t q, int32_t v, const char *want)
{
    char buf[16];
    sensor_format_value(q, v, buf, sizeof(buf));
    return strcmp(buf, want) == 0;
}

static bool shown_is(const sensor_state_t *s, sensor_quantity_t q, const char *want)
{
    char buf[STATUS_SCREEN_TEXT_LEN];
    status_screen_value(s, q, buf, sizeof(buf));
    return strcmp(buf, want) == 0;
}

static bool light_is(const sensor_state_t *s, int dark_level, const char *want)
{
    char buf[STATUS_SCREEN_TEXT_LEN];
    status_screen_light(s, dark_level, buf, sizeof(buf));
    return strcmp(buf, want) == 0;
}

static void test_model(void)
{
    sensor_t s = {.name = "fake", .ops = &s_ops};
    sensor_reading_t r = {.sequence = 9};
    int32_t v = 0;

    CHECK(sensor_init(&s) == SENSOR_OK);
    g_next.count = 0;
    CHECK(sensor_read(&s, &r) == SENSOR_ERR_READ_FAILED);
    g_next.count = SENSOR_MAX_MEASUREMENTS + 1;
    CHECK(sensor_read(&s, &r) == SENSOR_ERR_READ_FAILED);
    g_next.count = 1;
    g_next.measurements[0].quantity = (sensor_quantity_t)99;
    CHECK(sensor_read(&s, &r) == SENSOR_ERR_READ_FAILED);
    CHECK(r.sequence == 9);

    g_next.count = 2;
    g_next.measurements[0] = (sensor_measurement_t){SENSOR_QUANTITY_TEMPERATURE, 215};
    g_next.measurements[1] = (sensor_measurement_t){SENSOR_QUANTITY_HUMIDITY, 400};
    CHECK(sensor_read(&s, &r) == SENSOR_OK);
    CHECK(sensor_reading_find(&r, SENSOR_QUANTITY_HUMIDITY, &v) && v == 400);
    CHECK(!sensor_reading_find(&r, SENSOR_QUANTITY_DIGITAL_LEVEL, &v) && v == 400);
    CHECK(!sensor_reading_find(NULL, SENSOR_QUANTITY_RAW, &v));

    CHECK(strcmp(sensor_quantity_name(SENSOR_QUANTITY_TEMPERATURE), "temperature") == 0);
    CHECK(fmt_is(SENSOR_QUANTITY_TEMPERATURE, 215, "21.5C"));
    CHECK(fmt_is(SENSOR_QUANTITY_TEMPERATURE, -5, "-0.5C"));
    CHECK(fmt_is(SENSOR_QUANTITY_HUMIDITY, 400, "40.0%"));
    CHECK(fmt_is(SENSOR_QUANTITY_DIGITAL_LEVEL, 1, "1"));
}

static void test_screen(void)
{
    static oled_canvas_t c;
    sensor_state_t climate = {.name = "dht0", .status = SENSOR_ERR_NOT_READY};
    sensor_state_t light = {.name = "light0", .polled = true, .status = SENSOR_OK,
                            .reading = {.count = 1, .measurements = {{SENSOR_QUANTITY_DIGITAL_LEVEL, 1}}}};

    CHECK(shown_is(NULL, SENSOR_QUANTITY_TEMPERATURE, "N/A"));
    CHECK(shown_is(&climate, SENSOR_QUANTITY_TEMPERATURE, "--"));
    climate.polled = true;
    climate.status = SENSOR_OK;
    climate.reading = g_next;
    CHECK(shown_is(&climate, SENSOR_QUANTITY_TEMPERATURE, "21.5C"));
    CHECK(shown_is(&climate, SENSOR_QUANTITY_HUMIDITY, "40.0%"));
    /* Confirmed prototype polarity: 1 is dark, 0 is bright. */
    CHECK(light_is(&light, BOARD_LIGHT_SENSOR_DARK_LEVEL, "DARK"));
    CHECK(light_is(&light, 0, "BRIGHT"));
    light.reading.measurements[0].value = 0;
    CHECK(light_is(&light, BOARD_LIGHT_SENSOR_DARK_LEVEL, "BRIGHT"));
    CHECK(light_is(&light, 0, "DARK"));
    CHECK(light.reading.measurements[0].value == 0);
    CHECK(light_is(NULL, 1, "N/A"));
    CHECK(light_is(&climate, 1, "--"));
    light.polled = false;
    CHECK(light_is(&light, 1, "--"));
    light.polled = true;
    climate.status = SENSOR_ERR_READ_FAILED;
    CHECK(shown_is(&climate, SENSOR_QUANTITY_TEMPERATURE, "--"));
    CHECK(shown_is(&climate, SENSOR_QUANTITY_HUMIDITY, "--"));

    climate.status = SENSOR_OK;
    climate.reading.measurements[0].value = -200;
    climate.reading.measurements[1].value = 1000;
    for (int h = 32; h <= 64; h += 32) {
        int lit = 0;
        oled_canvas_init(&c, 128, h);
        status_screen_config_t cfg = {BOARD_LIGHT_SENSOR_DARK_LEVEL, false};
        status_screen_draw(&c, &cfg, &climate, &light, NULL, NULL);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < 128; x++) {
                if (oled_canvas_get(&c, x, y)) {
                    lit++;
                    CHECK(y < h);
                    if (h >= 64 && y == OLED_UI_HEADER_RULE_Y) {
                        CHECK(x >= 0 && x < 128);
                    } else {
                        CHECK(x > 1 && x < 126 && y > 1 && y < h - 2);
                    }
                }
            }
        }
        CHECK(lit > 100);
        if (h >= 64) {
            CHECK(oled_canvas_get(&c, 0, OLED_UI_HEADER_RULE_Y));
            {
                int header_lit = 0;
                for (int y = 0; y < OLED_UI_HEADER_HEIGHT; y++) {
                    for (int x = 0; x < 128; x++) {
                        header_lit += oled_canvas_get(&c, x, y);
                    }
                }
                CHECK(header_lit > 20);
            }
        }
        cfg.show_border = true;
        status_screen_draw(&c, &cfg, &climate, &light, NULL, NULL);
        CHECK(oled_canvas_get(&c, 0, 0));
    }
}

int main(void)
{
    test_model();
    test_screen();
    return check_result("measurement and screen");
}
