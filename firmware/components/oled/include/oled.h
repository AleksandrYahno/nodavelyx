#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "oled_canvas.h"

/*
 * I2C OLED driver for SSD1306 (128x64, 128x32) and SH1106 (128x64).
 *
 * The I2C address is discovered by scanning. The controller and resolution
 * cannot be read reliably over I2C, so the caller supplies them. Only a
 * single device answering at 0x3C or 0x3D is driven.
 *
 * Every transfer has a timeout. After a failure the display is offline and
 * oled_flush() retries initialization once OLED_MAINTENANCE_MS has passed.
 * While online, the setup and full frame are resent at the same interval so
 * that a display that lost power recovers.
 * All calls must come from one task at a time.
 */

#define OLED_MAINTENANCE_MS 10000

typedef enum {
    OLED_CONTROLLER_SSD1306 = 0,
    OLED_CONTROLLER_SH1106,
} oled_controller_t;

typedef struct {
    int sda_gpio;
    int scl_gpio;
    oled_controller_t controller;
    int width;
    int height;
    bool profile_verified;
} oled_config_t;

typedef struct {
    oled_config_t config;
    void *bus;
    void *device;
    uint8_t address;
    bool online;
    bool force_redraw;
    bool clock_started;
    uint32_t last_maintenance_ms;
    oled_canvas_t canvas;
    uint8_t shown[OLED_MAX_WIDTH * OLED_MAX_HEIGHT / 8];
} oled_t;

/*
 * oled must be zero-initialized. For a supported profile the canvas is usable
 * even if this fails.
 */
esp_err_t oled_init(oled_t *oled, const oled_config_t *config);

/*
 * Sends changed parts of oled->canvas to the display. now_ms is a monotonic
 * millisecond clock; wraparound is handled. The maintenance interval starts
 * at the first call.
 */
esp_err_t oled_flush(oled_t *oled, uint32_t now_ms);
