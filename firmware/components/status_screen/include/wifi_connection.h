#pragma once

#include <stdbool.h>
#include <stdint.h>

/*
 * UI connection state. This is independent of Wi-Fi discovery. A completed
 * scan never implies CONNECTED, and discovered RSSI is not connection signal.
 */

typedef enum {
    WIFI_CONNECTION_DISCONNECTED = 0,
    WIFI_CONNECTION_CONNECTING,
    WIFI_CONNECTION_CONNECTED,
    WIFI_CONNECTION_CONNECTION_LOST,
} wifi_connection_state_t;

typedef struct {
    wifi_connection_state_t state;
    int8_t rssi; /* valid only when state is CONNECTED */
    bool rssi_valid;
} wifi_connection_snapshot_t;

const char *wifi_connection_state_name(wifi_connection_state_t state);

/* Compact header label for the current connection state. */
const char *wifi_connection_label(const wifi_connection_snapshot_t *connection);

/* Signal bars 0..4 from a connected RSSI. Returns 0 when RSSI is unknown. */
unsigned wifi_connection_signal_bars(int8_t rssi);
