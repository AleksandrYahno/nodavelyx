#include <string.h>

#include "check.h"
#include "wifi_discovery.h"

static wifi_discovery_ap_t ap(const char *ssid, int rssi, uint8_t channel)
{
    wifi_discovery_ap_t item = {.rssi = (int8_t)rssi, .channel = channel};
    wifi_discovery_sanitize_ssid(item.ssid, sizeof(item.ssid), ssid);
    return item;
}

static void test_sanitize_and_truncate(void)
{
    char ssid[WIFI_DISCOVERY_SSID_MAX + 1];
    char shown[WIFI_DISCOVERY_SSID_DISPLAY_MAX + 1];

    wifi_discovery_sanitize_ssid(ssid, sizeof(ssid), "Cafe\x01Net");
    CHECK(strcmp(ssid, "CAFE?NET") == 0);
    wifi_discovery_sanitize_ssid(ssid, sizeof(ssid), "");
    CHECK(ssid[0] == '\0');
    wifi_discovery_format_ssid(shown, sizeof(shown), "", WIFI_DISCOVERY_SSID_DISPLAY_MAX);
    CHECK(strcmp(shown, "HIDDEN") == 0);
    wifi_discovery_format_ssid(shown, sizeof(shown), "ABCDEFGHIJKLMNOPQRSTUV", 16);
    CHECK(strcmp(shown, "ABCDEFGHIJKLMNOP") == 0);
    CHECK(strlen(shown) == 16);
}

static void test_strongest_selection(void)
{
    wifi_discovery_ap_t top[WIFI_DISCOVERY_TOP_APS];
    uint8_t count = 0;
    wifi_discovery_ap_t a = ap("WEAK", -80, 1);
    wifi_discovery_ap_t b = ap("MID", -60, 6);
    wifi_discovery_ap_t c = ap("BEST", -40, 11);
    wifi_discovery_ap_t d = ap("LOW", -90, 3);
    wifi_discovery_ap_t equal = ap("TIE", -40, 2);

    memset(top, 0, sizeof(top));
    wifi_discovery_consider_ap(NULL, &count, WIFI_DISCOVERY_TOP_APS, &a);
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, NULL);
    CHECK(count == 0);
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, &a);
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, &b);
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, &c);
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, &d);
    CHECK(count == 3);
    CHECK(strcmp(top[0].ssid, "BEST") == 0 && top[0].rssi == -40 && top[0].channel == 11);
    CHECK(strcmp(top[1].ssid, "MID") == 0 && top[1].rssi == -60);
    CHECK(strcmp(top[2].ssid, "WEAK") == 0 && top[2].rssi == -80);

    /* Equal RSSI keeps the earlier entry ahead. */
    wifi_discovery_consider_ap(top, &count, WIFI_DISCOVERY_TOP_APS, &equal);
    CHECK(strcmp(top[0].ssid, "BEST") == 0);
    CHECK(strcmp(top[1].ssid, "TIE") == 0 && top[1].rssi == -40);
    CHECK(strcmp(top[2].ssid, "MID") == 0);
}

static void test_bounds_and_states(void)
{
    char ssid[WIFI_DISCOVERY_SSID_MAX + 1];
    char long_name[40];
    char shown[8];
    wifi_discovery_snapshot_t snapshot = {0};

    memset(long_name, 'A', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    wifi_discovery_sanitize_ssid(ssid, sizeof(ssid), long_name);
    CHECK(strlen(ssid) == WIFI_DISCOVERY_SSID_MAX);
    CHECK(ssid[WIFI_DISCOVERY_SSID_MAX] == '\0');
    wifi_discovery_sanitize_ssid(ssid, 1, "ABC");
    CHECK(ssid[0] == '\0');
    wifi_discovery_format_ssid(shown, sizeof(shown), NULL, 4);
    CHECK(strcmp(shown, "HIDDEN") == 0);
    wifi_discovery_format_ssid(shown, sizeof(shown), "NETWORK", 0);
    CHECK(shown[0] == '\0');

    CHECK(strcmp(wifi_discovery_state_name(WIFI_DISCOVERY_IDLE), "IDLE") == 0);
    CHECK(strcmp(wifi_discovery_state_name(WIFI_DISCOVERY_INITIALIZING), "INITIALIZING") == 0);
    CHECK(strcmp(wifi_discovery_state_name(WIFI_DISCOVERY_SCANNING), "SCANNING") == 0);
    CHECK(strcmp(wifi_discovery_state_name(WIFI_DISCOVERY_COMPLETED), "COMPLETED") == 0);
    CHECK(strcmp(wifi_discovery_state_name(WIFI_DISCOVERY_FAILED), "FAILED") == 0);
    CHECK(strcmp(wifi_discovery_state_name((wifi_discovery_state_t)99), "UNKNOWN") == 0);
    CHECK(snapshot.state == WIFI_DISCOVERY_IDLE);
    CHECK(snapshot.ap_count == 0);
}

int main(void)
{
    test_sanitize_and_truncate();
    test_strongest_selection();
    test_bounds_and_states();
    return check_result("Wi-Fi discovery");
}
