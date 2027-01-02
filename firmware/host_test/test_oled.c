#include <string.h>

#include "board.h"
#include "check.h"
#include "driver/i2c_master.h"
#include "oled.h"

struct stub_i2c_bus { int unused; };
struct stub_i2c_dev { int unused; };
static struct stub_i2c_bus g_bus;
static struct stub_i2c_dev g_dev;

static struct {
    bool present[128];
    esp_err_t bus_result;
    esp_err_t probe_error;
    esp_err_t tx_result;
    int probes;
    int devices;
    uint16_t address;
    int pages;
    int columns;
    size_t offset;
    int transfers;
    uint8_t setup[32];
    size_t setup_len;
    uint8_t last_page_cmd[4];
    uint8_t ram[8][128];
    bool on;
} g;

static oled_t g_oled;
static uint32_t g_now;
static oled_config_t g_cfg;

esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *config, i2c_master_bus_handle_t *bus)
{
    CHECK((int)config->sda_io_num == 21 && (int)config->scl_io_num == 22);
    if (g.bus_result == ESP_OK) {
        *bus = &g_bus;
    }
    return g.bus_result;
}

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t *config,
                                    i2c_master_dev_handle_t *dev)
{
    (void)bus;
    g.address = config->device_address;
    g.devices++;
    *dev = &g_dev;
    return ESP_OK;
}

esp_err_t i2c_master_probe(i2c_master_bus_handle_t bus, uint16_t address, int timeout_ms)
{
    (void)bus;
    CHECK(timeout_ms > 0);
    g.probes++;
    if (g.probe_error != ESP_OK) {
        return g.probe_error;
    }
    return g.present[address] ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t *data, size_t len, int timeout_ms)
{
    (void)dev;
    CHECK(timeout_ms > 0);
    g.transfers++;
    if (g.tx_result != ESP_OK) {
        return g.tx_result;
    }
    if (data[0] == 0x40) {
        size_t col = (size_t)((g.last_page_cmd[2] & 0x0F) | ((g.last_page_cmd[3] & 0x0F) << 4)) - g.offset;
        CHECK(col + len - 1 <= 128);
        memcpy(&g.ram[g.last_page_cmd[1] & 7][col], data + 1, len - 1);
        g.columns += (int)len - 1;
        g.pages++;
    } else if (len == 4) {
        memcpy(g.last_page_cmd, data, 4);
    } else if (len == 2) {
        g.on = data[1] == 0xAF;
    } else {
        memcpy(g.setup, data, len);
        g.setup_len = len;
    }
    return ESP_OK;
}

static int setup_arg(uint8_t cmd)
{
    for (size_t i = 1; i + 1 < g.setup_len; i++) {
        if (g.setup[i] == cmd) {
            return g.setup[i + 1];
        }
    }
    return -1;
}

static void reset(void)
{
    memset(&g, 0, sizeof(g));
    memset(&g_oled, 0, sizeof(g_oled));
    g_now = UINT32_MAX - 3000; /* exercises clock wraparound */
    g_cfg = (oled_config_t){BOARD_I2C_SDA_GPIO, BOARD_I2C_SCL_GPIO, OLED_CONTROLLER_SSD1306, 128, 64, false};
}

static esp_err_t flush_until_retry(void)
{
    int probes = g.probes;
    CHECK(oled_flush(&g_oled, g_now) == ESP_ERR_INVALID_STATE);
    g_now += OLED_MAINTENANCE_MS - 1;
    CHECK(oled_flush(&g_oled, g_now) == ESP_ERR_INVALID_STATE);
    CHECK(g.probes == probes);
    g_now += 1;
    return oled_flush(&g_oled, g_now);
}

static void test_ssd1306(void)
{
    reset();
    g.present[0x3D] = true;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_OK);
    CHECK(g.address == 0x3D && g.on && g.pages == 8);
    CHECK(g.setup[1] == 0xAE && setup_arg(0xA8) == 63 && setup_arg(0x8D) == 0x14 && setup_arg(0xDA) == 0x12);
    CHECK(g.last_page_cmd[2] == 0);
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_INVALID_STATE);

    g.pages = 0;
    CHECK(oled_flush(&g_oled, g_now) == ESP_OK && g.pages == 0);
    g.columns = 0;
    oled_canvas_set(&g_oled.canvas, 5, 9);
    CHECK(oled_flush(&g_oled, g_now) == ESP_OK && g.pages == 1);
    CHECK(g.ram[1][5] == 0x02 && g.columns == 1);
    oled_canvas_set(&g_oled.canvas, 100, 9);
    oled_canvas_set(&g_oled.canvas, 127, 9);
    CHECK(oled_flush(&g_oled, g_now) == ESP_OK && g.columns == 29);
    CHECK(g.ram[1][100] == 0x02 && g.ram[1][127] == 0x02);

    g.pages = 0;
    for (int i = 0; i < 50; i++) {
        CHECK(oled_flush(&g_oled, g_now) == ESP_OK);
    }
    CHECK(g.pages == 0);
    g_now += OLED_MAINTENANCE_MS;
    CHECK(oled_flush(&g_oled, g_now) == ESP_OK);
    CHECK(g.pages == 8 && g.setup[1] == 0xAF);
}

static void test_other_profiles(void)
{
    reset();
    g.present[0x3C] = true;
    g_cfg.height = 32;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_OK);
    CHECK(g.pages == 4 && setup_arg(0xA8) == 31 && setup_arg(0xDA) == 0x02);

    reset();
    g.present[0x3C] = true;
    g_cfg.controller = OLED_CONTROLLER_SH1106;
    g.offset = 2;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_OK);
    CHECK(setup_arg(0xAD) == 0x8B && g.last_page_cmd[2] == 2);
    oled_canvas_set(&g_oled.canvas, 20, 0);
    CHECK(oled_flush(&g_oled, g_now) == ESP_OK && g.ram[0][20] == 1);

    reset();
    g_cfg.width = 64;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_INVALID_ARG);
    CHECK(oled_flush(&g_oled, g_now) == ESP_ERR_INVALID_STATE);
    CHECK(oled_init(NULL, &g_cfg) == ESP_ERR_INVALID_ARG);
}

static void test_discovery_failures(void)
{
    reset();
    g.bus_result = ESP_ERR_NO_MEM;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_NO_MEM);
    CHECK(oled_flush(&g_oled, g_now) == ESP_ERR_INVALID_STATE);

    reset();
    g.present[0x50] = true;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_NOT_FOUND);
    CHECK(g.devices == 0 && g.transfers == 0);
    CHECK(g_oled.canvas.width == 128);

    reset();
    g.present[0x3C] = g.present[0x3D] = true;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_INVALID_STATE);
    CHECK(g.transfers == 0);

    reset();
    g.probe_error = ESP_ERR_TIMEOUT;
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_TIMEOUT);
    CHECK(g.probes == 1);
}

static void test_recovery(void)
{
    reset();
    CHECK(oled_init(&g_oled, &g_cfg) == ESP_ERR_NOT_FOUND);
    oled_canvas_set(&g_oled.canvas, 0, 0);
    g.present[0x3C] = true;
    CHECK(flush_until_retry() == ESP_OK);
    CHECK(g_oled.online && g.ram[0][0] == 1);

    g.tx_result = ESP_ERR_TIMEOUT;
    g.transfers = 0;
    oled_canvas_set(&g_oled.canvas, 1, 0);
    CHECK(oled_flush(&g_oled, g_now) == ESP_ERR_TIMEOUT);
    CHECK(g.transfers == 1 && !g_oled.online);
    CHECK(flush_until_retry() == ESP_ERR_TIMEOUT);
    g.present[0x3C] = false;
    CHECK(flush_until_retry() == ESP_ERR_NOT_FOUND);
    g.present[0x3C] = true;
    g.tx_result = ESP_OK;
    CHECK(flush_until_retry() == ESP_OK);
    CHECK(g.devices == 1 && g.ram[0][1] == 1);
}

static void test_canvas(void)
{
    static oled_canvas_t c;
    oled_canvas_init(&c, 128, 64);
    oled_canvas_set(&c, -1, 0);
    oled_canvas_set(&c, 128, 64);
    for (size_t i = 0; i < sizeof(c.pixels); i++) {
        CHECK(c.pixels[i] == 0);
    }
    oled_canvas_border(&c);
    CHECK(oled_canvas_header_height(&c) == OLED_UI_HEADER_HEIGHT);
    CHECK(oled_canvas_content_top(&c) == OLED_UI_CONTENT_TOP);
    CHECK(oled_canvas_get(&c, 0, 0) && oled_canvas_get(&c, 127, 63) && !oled_canvas_get(&c, 1, 1));
    oled_canvas_clear(&c);
    CHECK(oled_canvas_text(&c, 0, 0, 1, "L") == 6);
    CHECK(c.pixels[0] == 0x7F && c.pixels[1] == 0x40);
    CHECK(oled_canvas_text(&c, 120, 60, 2, "overflow") == 120 + 8 * 12);
}

int main(void)
{
    test_ssd1306();
    test_other_profiles();
    test_discovery_failures();
    test_recovery();
    test_canvas();
    return check_result("OLED");
}
