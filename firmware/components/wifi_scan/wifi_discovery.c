#include "wifi_discovery.h"

#include <string.h>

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
