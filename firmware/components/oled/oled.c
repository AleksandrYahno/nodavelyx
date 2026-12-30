#include "oled.h"

#include <string.h>

#include "driver/i2c_master.h"
#include "esp_log.h"

#define OLED_I2C_HZ 100000
#define OLED_TIMEOUT_MS 100
#define OLED_PROBE_TIMEOUT_MS 20
#define OLED_CTRL_CMD 0x00
#define OLED_CTRL_DATA 0x40

static const char *TAG = "oled";

static const char *oled_controller_name(oled_controller_t controller)
{
    return controller == OLED_CONTROLLER_SH1106 ? "SH1106" : "SSD1306";
}

static bool oled_profile_supported(const oled_config_t *config)
{
    if (config->width != 128) {
        return false;
    }
    if (config->controller == OLED_CONTROLLER_SSD1306) {
        return config->height == 64 || config->height == 32;
    }
    return config->controller == OLED_CONTROLLER_SH1106 && config->height == 64;
}

static esp_err_t oled_send(oled_t *oled, const uint8_t *data, size_t len)
{
    return i2c_master_transmit((i2c_master_dev_handle_t)oled->device, data, len, OLED_TIMEOUT_MS);
}

static esp_err_t oled_find(oled_t *oled, bool full_scan)
{
    int first = full_scan ? 0x08 : 0x3C;
    int last = full_scan ? 0x77 : 0x3D;
    int candidates = 0;
    int others = 0;

    for (int addr = first; addr <= last; addr++) {
        esp_err_t err = i2c_master_probe((i2c_master_bus_handle_t)oled->bus, (uint16_t)addr, OLED_PROBE_TIMEOUT_MS);
        if (err == ESP_ERR_NOT_FOUND) {
            continue;
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "I2C probe at 0x%02x failed: %s", addr, esp_err_to_name(err));
            return err;
        }
        if (full_scan) {
            ESP_LOGI(TAG, "I2C device found at 0x%02x", addr);
        }
        if (addr == 0x3C || addr == 0x3D) {
            oled->address = (uint8_t)addr;
            candidates++;
        } else {
            others++;
        }
    }

    if (candidates == 0) {
        if (others > 0) {
            ESP_LOGE(TAG, "No OLED at 0x3C or 0x3D; other I2C devices are left untouched");
        }
        return ESP_ERR_NOT_FOUND;
    }
    if (candidates > 1) {
        ESP_LOGE(TAG, "Devices answered at both 0x3C and 0x3D; not choosing one");
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

static esp_err_t oled_configure(oled_t *oled, bool display_off)
{
    uint8_t height = (uint8_t)oled->config.height;
    /* A refresh skips display-off to avoid flicker. */
    uint8_t first = display_off ? 0xAE : 0xAF;

    if (oled->config.controller == OLED_CONTROLLER_SH1106) {
        const uint8_t cmds[] = {
            OLED_CTRL_CMD, first, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xAD, 0x8B,
            0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x80, 0xD9, 0x1F, 0xDB, 0x40, 0xA4, 0xA6,
        };
        return oled_send(oled, cmds, sizeof(cmds));
    }

    const uint8_t cmds[] = {
        OLED_CTRL_CMD, first, 0xD5, 0x80, 0xA8, (uint8_t)(height - 1), 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, height == 64 ? 0x12 : 0x02,
        0x81, height == 64 ? 0xCF : 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E,
    };
    return oled_send(oled, cmds, sizeof(cmds));
}

static esp_err_t oled_write_pages(oled_t *oled)
{
    size_t width = (size_t)oled->config.width;
    uint8_t offset = oled->config.controller == OLED_CONTROLLER_SH1106 ? 2 : 0;
    uint8_t data[1 + OLED_MAX_WIDTH];

    data[0] = OLED_CTRL_DATA;

    for (int page = 0; page < oled->config.height / 8; page++) {
        const uint8_t *src = &oled->canvas.pixels[page * width];
        uint8_t *shown = &oled->shown[page * width];
        size_t first = 0;
        size_t end = width;
        esp_err_t err;

        /* Send only the span between the first and last changed column. */
        if (!oled->force_redraw) {
            while (first < end && src[first] == shown[first]) {
                first++;
            }
            while (end > first && src[end - 1] == shown[end - 1]) {
                end--;
            }
            if (first == end) {
                continue;
            }
        }

        uint8_t column = (uint8_t)(first + offset);
        const uint8_t cmds[] = {OLED_CTRL_CMD, (uint8_t)(0xB0 | page), (uint8_t)(column & 0x0F),
                                (uint8_t)(0x10 | (column >> 4))};
        err = oled_send(oled, cmds, sizeof(cmds));
        if (err != ESP_OK) {
            return err;
        }
        memcpy(&data[1], &src[first], end - first);
        err = oled_send(oled, data, end - first + 1);
        if (err != ESP_OK) {
            return err;
        }
        memcpy(&shown[first], &src[first], end - first);
    }
    oled->force_redraw = false;
    return ESP_OK;
}

static esp_err_t oled_offline(oled_t *oled, esp_err_t err)
{
    oled->online = false;
    return err;
}

static const uint8_t s_display_on[] = {OLED_CTRL_CMD, 0xAF};

static esp_err_t oled_start(oled_t *oled, bool full_scan)
{
    esp_err_t err;

    if (oled->device != NULL) {
        /* Reuse the handle so recovery does not reallocate it. */
        err = i2c_master_probe((i2c_master_bus_handle_t)oled->bus, oled->address, OLED_PROBE_TIMEOUT_MS);
    } else {
        err = oled_find(oled, full_scan);
        if (err == ESP_OK) {
            const i2c_device_config_t dev_config = {
                .dev_addr_length = I2C_ADDR_BIT_LEN_7,
                .device_address = oled->address,
                .scl_speed_hz = OLED_I2C_HZ,
            };
            i2c_master_dev_handle_t device = NULL;
            err = i2c_master_bus_add_device((i2c_master_bus_handle_t)oled->bus, &dev_config, &device);
            if (err == ESP_OK) {
                oled->device = device;
            }
        }
    }
    if (err != ESP_OK) {
        return oled_offline(oled, err);
    }

    err = oled_configure(oled, true);
    if (err == ESP_OK) {
        oled->force_redraw = true;
        err = oled_write_pages(oled);
    }
    if (err == ESP_OK) {
        err = oled_send(oled, s_display_on, sizeof(s_display_on));
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OLED setup at 0x%02x failed: %s", oled->address, esp_err_to_name(err));
        return oled_offline(oled, err);
    }

    oled->online = true;
    ESP_LOGI(TAG, "OLED at 0x%02x accepted %s %dx%d setup", oled->address,
             oled_controller_name(oled->config.controller), oled->config.width, oled->config.height);
    if (!oled->config.profile_verified) {
        ESP_LOGW(TAG, "Controller and resolution are an unverified assumption; check the border visually");
    }
    return ESP_OK;
}

esp_err_t oled_init(oled_t *oled, const oled_config_t *config)
{
    if (oled == NULL || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (oled->bus != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!oled_profile_supported(config)) {
        ESP_LOGE(TAG, "Unsupported OLED profile %dx%d", config->width, config->height);
        return ESP_ERR_INVALID_ARG;
    }

    oled->config = *config;
    oled_canvas_init(&oled->canvas, config->width, config->height);

    const i2c_master_bus_config_t bus_config = {
        .i2c_port = -1,
        .sda_io_num = (gpio_num_t)config->sda_gpio,
        .scl_io_num = (gpio_num_t)config->scl_gpio,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = 1,
    };
    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = i2c_new_master_bus(&bus_config, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed: %s", esp_err_to_name(err));
        return err;
    }
    oled->bus = bus;
    ESP_LOGI(TAG, "I2C bus ready: SDA GPIO%d, SCL GPIO%d, %d Hz", config->sda_gpio, config->scl_gpio, OLED_I2C_HZ);

    return oled_start(oled, true);
}

esp_err_t oled_flush(oled_t *oled, uint32_t now_ms)
{
    esp_err_t err = ESP_OK;
    bool due;

    if (oled == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (oled->bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (!oled->clock_started) {
        oled->clock_started = true;
        oled->last_maintenance_ms = now_ms;
    }
    due = (uint32_t)(now_ms - oled->last_maintenance_ms) >= OLED_MAINTENANCE_MS;
    if (due) {
        oled->last_maintenance_ms = now_ms;
    }

    if (!oled->online) {
        return due ? oled_start(oled, false) : ESP_ERR_INVALID_STATE;
    }

    if (due) {
        oled->force_redraw = true;
        err = oled_configure(oled, false);
        if (err == ESP_OK) {
            err = oled_send(oled, s_display_on, sizeof(s_display_on));
        }
    }
    if (err == ESP_OK) {
        err = oled_write_pages(oled);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OLED transfer failed: %s; will retry", esp_err_to_name(err));
        oled->last_maintenance_ms = now_ms;
        return oled_offline(oled, err);
    }
    return ESP_OK;
}
