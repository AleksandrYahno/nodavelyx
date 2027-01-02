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
#define WIFI_DISCOVERY_MAX_LOGGED_APS 32
#define WIFI_DISCOVERY_LOG_SSID_MAX 32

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

/*
 * Copies src into dst for serial logging. Control and non-ASCII bytes become
 * '?'. Empty names become "(hidden)". The result is always terminated and
 * never longer than WIFI_DISCOVERY_LOG_SSID_MAX characters.
 */
void wifi_discovery_log_ssid(char *dst, size_t dst_size, const char *src);

/* Inserts ap into a strongest-first list of at most top_max entries. */
void wifi_discovery_consider_ap(wifi_discovery_ap_t *top, uint8_t *top_count, uint8_t top_max,
                                const wifi_discovery_ap_t *ap);

/* Writes a display SSID: HIDDEN for empty names, otherwise a truncated copy. */
void wifi_discovery_format_ssid(char *dst, size_t dst_size, const char *ssid, size_t max_chars);

const char *wifi_discovery_state_name(wifi_discovery_state_t state);

/*
 * Portable scan-result collector. Driver records are added one at a time.
 * Zero networks is a successful scan. A retrieval error or a premature end
 * of the AP list is a failure and must not be published as COMPLETED.
 */
typedef struct {
    wifi_discovery_snapshot_t snapshot;
    uint16_t expected;
    uint16_t retrieved;
    uint16_t logged;
    bool failed;
} wifi_discovery_collect_t;

void wifi_discovery_collect_begin(wifi_discovery_collect_t *collect, uint16_t expected, uint32_t duration_ms);

/*
 * Records one successfully retrieved access point. Returns true when this
 * record should be written to the serial log. Logging stays bounded even
 * when more records are retrieved.
 */
bool wifi_discovery_collect_add(wifi_discovery_collect_t *collect, const char *raw_ssid, int8_t rssi,
                                uint8_t channel);

void wifi_discovery_collect_fail(wifi_discovery_collect_t *collect);

/* Call after the AP list is exhausted or retrieval stopped. */
void wifi_discovery_collect_end(wifi_discovery_collect_t *collect);

bool wifi_discovery_collect_succeeded(const wifi_discovery_collect_t *collect);

/*
 * The scan event group may be deleted only when the Wi-Fi event handler
 * cannot run. That is true when the handler was never registered or was
 * safely unregistered, or when the event loop that would dispatch it has
 * been destroyed.
 */
bool wifi_discovery_may_release_scan_events(bool handler_removed, bool event_loop_destroyed);
