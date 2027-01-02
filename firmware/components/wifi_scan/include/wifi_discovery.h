#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Portable Wi-Fi discovery snapshot. Driver-owned scan records are copied
 * into this structure before they are released. The UI never sees driver
 * memory.
 */

#define WIFI_DISCOVERY_SSID_MAX 32
#define WIFI_DISCOVERY_TOP_APS 3
#define WIFI_DISCOVERY_SSID_DISPLAY_MAX 16

typedef enum {
    WIFI_DISCOVERY_IDLE = 0,
    WIFI_DISCOVERY_INITIALIZING,
    WIFI_DISCOVERY_SCANNING,
    WIFI_DISCOVERY_COMPLETED,
    WIFI_DISCOVERY_FAILED,
} wifi_discovery_state_t;

typedef enum {
    WIFI_DISCOVERY_ERR_NONE = 0,
    WIFI_DISCOVERY_ERR_START,
    WIFI_DISCOVERY_ERR_INIT,
    WIFI_DISCOVERY_ERR_SCAN,
    WIFI_DISCOVERY_ERR_TIMEOUT,
} wifi_discovery_error_t;

typedef struct {
    char ssid[WIFI_DISCOVERY_SSID_MAX + 1];
    int8_t rssi;
    uint8_t channel;
} wifi_discovery_ap_t;

typedef struct {
    wifi_discovery_state_t state;
    wifi_discovery_error_t error;
    uint16_t ap_count;
    uint8_t top_count;
    uint32_t duration_ms;
    wifi_discovery_ap_t top[WIFI_DISCOVERY_TOP_APS];
} wifi_discovery_snapshot_t;

/* Copies src into dst, replacing unsupported characters and forcing a terminator. */
void wifi_discovery_sanitize_ssid(char *dst, size_t dst_size, const char *src);

/* Inserts ap into a strongest-first list of at most top_max entries. */
void wifi_discovery_consider_ap(wifi_discovery_ap_t *top, uint8_t *top_count, uint8_t top_max,
                                const wifi_discovery_ap_t *ap);

/* Writes a display SSID: HIDDEN for empty names, otherwise a truncated copy. */
void wifi_discovery_format_ssid(char *dst, size_t dst_size, const char *ssid, size_t max_chars);

const char *wifi_discovery_state_name(wifi_discovery_state_t state);
