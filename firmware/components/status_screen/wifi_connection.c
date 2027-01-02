#include "wifi_connection.h"

#include <stddef.h>

const char *wifi_connection_state_name(wifi_connection_state_t state)
{
    switch (state) {
    case WIFI_CONNECTION_DISCONNECTED:
        return "DISCONNECTED";
    case WIFI_CONNECTION_CONNECTING:
        return "CONNECTING";
    case WIFI_CONNECTION_CONNECTED:
        return "CONNECTED";
    case WIFI_CONNECTION_CONNECTION_LOST:
        return "CONNECTION_LOST";
    }
    return "UNKNOWN";
}

const char *wifi_connection_label(const wifi_connection_snapshot_t *connection)
{
    wifi_connection_state_t state = WIFI_CONNECTION_DISCONNECTED;

    if (connection != NULL) {
        state = connection->state;
    }
    switch (state) {
    case WIFI_CONNECTION_CONNECTING:
        return "LINKING";
    case WIFI_CONNECTION_CONNECTED:
        return "ONLINE";
    case WIFI_CONNECTION_CONNECTION_LOST:
        return "LOST";
    case WIFI_CONNECTION_DISCONNECTED:
    default:
        return "OFFLINE";
    }
}

unsigned wifi_connection_signal_bars(int8_t rssi)
{
    if (rssi >= -55) {
        return 4;
    }
    if (rssi >= -67) {
        return 3;
    }
    if (rssi >= -75) {
        return 2;
    }
    if (rssi >= -85) {
        return 1;
    }
    return 0;
}
