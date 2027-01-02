#include "wifi_discovery.h"

#include <string.h>

static void copy_bounded(char *dst, size_t dst_size, const char *src, size_t max_chars)
{
    size_t i = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    dst[0] = '\0';
    if (src == NULL) {
        return;
    }
    while (src[i] != '\0' && i + 1 < dst_size && i < max_chars) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void wifi_discovery_sanitize_ssid(char *dst, size_t dst_size, const char *src)
{
    size_t i = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    while (src[i] != '\0' && i + 1 < dst_size && i < WIFI_DISCOVERY_SSID_MAX) {
        unsigned char c = (unsigned char)src[i];
        if (c >= 'a' && c <= 'z') {
            c = (unsigned char)(c - 'a' + 'A');
        }
        dst[i] = (c < 0x20 || c > 0x5F) ? '?' : (char)c;
        i++;
    }
    dst[i] = '\0';
}

void wifi_discovery_log_ssid(char *dst, size_t dst_size, const char *src)
{
    size_t i = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (src == NULL || src[0] == '\0') {
        copy_bounded(dst, dst_size, "(hidden)", WIFI_DISCOVERY_LOG_SSID_MAX);
        return;
    }

    while (src[i] != '\0' && i + 1 < dst_size && i < WIFI_DISCOVERY_LOG_SSID_MAX) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c < 0x20 || c > 0x7E) ? '?' : (char)c;
        i++;
    }
    dst[i] = '\0';
}

void wifi_discovery_consider_ap(wifi_discovery_ap_t *top, uint8_t *top_count, uint8_t top_max,
                                const wifi_discovery_ap_t *ap)
{
    uint8_t i;
    uint8_t count;

    if (top == NULL || top_count == NULL || ap == NULL || top_max == 0) {
        return;
    }

    count = *top_count;
    if (count > top_max) {
        count = top_max;
    }

    i = count;
    while (i > 0 && ap->rssi > top[i - 1].rssi) {
        if (i < top_max) {
            top[i] = top[i - 1];
        }
        i--;
    }
    if (i < top_max) {
        top[i] = *ap;
        if (count < top_max) {
            *top_count = (uint8_t)(count + 1);
        } else {
            *top_count = top_max;
        }
    }
}

void wifi_discovery_format_ssid(char *dst, size_t dst_size, const char *ssid, size_t max_chars)
{
    size_t len;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (ssid == NULL || ssid[0] == '\0') {
        strncpy(dst, "HIDDEN", dst_size - 1);
        dst[dst_size - 1] = '\0';
        return;
    }

    len = strlen(ssid);
    if (max_chars == 0) {
        dst[0] = '\0';
        return;
    }
    if (len > max_chars) {
        len = max_chars;
    }
    if (len >= dst_size) {
        len = dst_size - 1;
    }
    memcpy(dst, ssid, len);
    dst[len] = '\0';
}

const char *wifi_discovery_state_name(wifi_discovery_state_t state)
{
    switch (state) {
    case WIFI_DISCOVERY_IDLE:
        return "IDLE";
    case WIFI_DISCOVERY_INITIALIZING:
        return "INITIALIZING";
    case WIFI_DISCOVERY_SCANNING:
        return "SCANNING";
    case WIFI_DISCOVERY_COMPLETED:
        return "COMPLETED";
    case WIFI_DISCOVERY_FAILED:
        return "FAILED";
    }
    return "UNKNOWN";
}

void wifi_discovery_collect_begin(wifi_discovery_collect_t *collect, uint16_t expected, uint32_t duration_ms)
{
    if (collect == NULL) {
        return;
    }
    *collect = (wifi_discovery_collect_t){
        .snapshot = {
            .state = WIFI_DISCOVERY_COMPLETED,
            .error = WIFI_DISCOVERY_ERR_NONE,
            .ap_count = expected,
            .duration_ms = duration_ms,
        },
        .expected = expected,
    };
}

bool wifi_discovery_collect_add(wifi_discovery_collect_t *collect, const char *raw_ssid, int8_t rssi,
                                uint8_t channel)
{
    wifi_discovery_ap_t ap = {0};
    bool should_log;

    if (collect == NULL || collect->failed) {
        return false;
    }

    wifi_discovery_sanitize_ssid(ap.ssid, sizeof(ap.ssid), raw_ssid);
    ap.rssi = rssi;
    ap.channel = channel;
    wifi_discovery_consider_ap(collect->snapshot.top, &collect->snapshot.top_count, WIFI_DISCOVERY_TOP_APS,
                               &ap);
    collect->retrieved++;

    should_log = collect->logged < WIFI_DISCOVERY_MAX_LOGGED_APS;
    if (should_log) {
        collect->logged++;
    }
    return should_log;
}

void wifi_discovery_collect_fail(wifi_discovery_collect_t *collect)
{
    if (collect == NULL) {
        return;
    }
    collect->failed = true;
    collect->snapshot.state = WIFI_DISCOVERY_FAILED;
    collect->snapshot.error = WIFI_DISCOVERY_ERR_SCAN;
}

void wifi_discovery_collect_end(wifi_discovery_collect_t *collect)
{
    if (collect == NULL) {
        return;
    }
    if (collect->failed || collect->retrieved != collect->expected) {
        wifi_discovery_collect_fail(collect);
        return;
    }
    collect->snapshot.state = WIFI_DISCOVERY_COMPLETED;
    collect->snapshot.error = WIFI_DISCOVERY_ERR_NONE;
}

bool wifi_discovery_collect_succeeded(const wifi_discovery_collect_t *collect)
{
    return collect != NULL && !collect->failed && collect->snapshot.state == WIFI_DISCOVERY_COMPLETED;
}

bool wifi_discovery_may_release_scan_events(bool handler_removed, bool event_loop_destroyed)
{
    return handler_removed || event_loop_destroyed;
}
