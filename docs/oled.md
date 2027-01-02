# OLED interface

Firmware 0.4.0 draws the JARVIS dashboard on the prototype's 128x64 SSD1306-compatible panel. The framebuffer is monochrome. The glass itself is dual-color: rows 0–15 appear yellow, and rows 16–63 appear blue. Firmware cannot change those colors.

The previous reserved-band layout, which left rows 0–15 blank, is not used. Shared layout constants live in `firmware/components/oled/include/oled_canvas.h` and `firmware/components/status_screen/include/status_screen.h`.

## Typography

Every label, value, and status string uses the native 5x7 font at scale 1. Character advance is 6 px. Temperature and humidity are not enlarged.

| Token | Meaning |
|---|---|
| `--` | Sensor present but not yet polled, or the last read failed |
| `N/A` | Sensor was not bound |
| `BRIGHT` / `DARK` | Light level after applying `BOARD_LIGHT_SENSOR_DARK_LEVEL` |

A failed climate reading does not replace a still-valid light reading, and the reverse is also true.

## System header

Rows 0–15 are the system header. Text is at `y=4`, and a full-width separator is at `y=15`. Content starts at row 16. The left margin is 4 px.

| Screen | Left | Right |
|---|---|---|
| Dashboard | `JARVIS` | Connection label and 11x9 Wi-Fi icon |
| Startup | `JARVIS` | `BOOTING` |
| Wi-Fi scan | `WI-FI` | `SCANNING` |
| Wi-Fi results | `WI-FI` | `N FOUND` |
| Scan failure | `WI-FI` | `FAILED` |
| Complete sensor failure | `JARVIS` | `RETRYING` or `UNAVAILABLE` |

## Connection and discovery

Discovery and connection are separate models.

A completed scan never means the device is associated with a network. The runtime connection state stays `DISCONNECTED`, so the dashboard header reads `OFFLINE` with a crossed-out Wi-Fi icon. Discovered RSSI is used only for the signal bars next to SSIDs on the results screen. It is not treated as connected signal strength.

The connection UI also has labels and icons for later work. They are drawn only when a connection snapshot says so. Firmware 0.4.0 never sets those states.

| Connection state | Header | Icon | Runtime |
|---|---|---|---|
| `DISCONNECTED` | `OFFLINE` | Crossed-out Wi-Fi | Yes, the only runtime state |
| `CONNECTING` | `LINKING` | Pulsing signal arcs | UI preview and host tests only |
| `CONNECTED` | `ONLINE` | Signal bars from a connected RSSI | UI preview and host tests only |
| `CONNECTION_LOST` | `LOST` | Warning mark | UI preview and host tests only |

While discovery is `INITIALIZING` or `SCANNING`, the header icon shows animated signal arcs. That animation describes the scan, not a connection.

## Dashboard

| Element | Coordinate |
|---|---|
| Header text | `y=4` |
| Header separator | `y=15` |
| `TEMP` and value | `y=20` |
| `HUMIDITY` and value | `y=30` |
| `LIGHT` and value | `y=40` |
| Footer separator | `y=50` |
| Footer text | `y=55` |

Labels are left-aligned. Values are right-aligned. The normal footer is `LAST SCAN` and either `N AP` or `--` when no scan has completed.

A partial failure keeps the readable measurements and replaces the footer with `RETRYING` or `UNAVAILABLE`. `UNAVAILABLE` starts at five consecutive failures. A 12x7 cat face is drawn at `(112, 55)` and does not cover the footer text.

## Startup, scan, and results

The boot cat stays on screen for 2000 ms after the first successful flush, even if sensors are already ready. The display task records that timestamp after `oled_flush()` returns success. The compact cat is original 32x20 artwork at `(48, 20)`, with 12 frames at 140 ms. The centered description at `y=43` is `STARTING` during boot, `SCANNING` during discovery, and `RETRYING` or `UNAVAILABLE` during complete sensor failure. A four-step activity indicator is at `y=55`.

| Phase | Minimum time | What follows |
|---|---|---|
| Boot | 2000 ms from first successful flush | Scan, results, or scan failure, depending on discovery |
| Scan | 1500 ms while discovery is busy | Results on success, failure screen on error or timeout |
| Results | 5000 ms from the first successful flush of that screen | Dashboard |
| Scan failure | 1500 ms from the first successful flush of that screen | Dashboard |

The scan screen does not invent a progress percentage. If discovery has not finished after 30000 ms from the first successful boot flush, the failure screen is shown and the dashboard still becomes reachable. If the OLED never accepts a frame, the same 30000 ms bound starts at screen-manager init, and a 10000 ms fallback advances startup so the dashboard is not held forever.

The 128x64 results screen lists up to three strongest access points at `y=22`, `y=36`, and `y=50`. Each row shows the SSID, compact signal bars, and a right-aligned RSSI. An empty SSID is shown as `HIDDEN`. Names that do not fit are truncated. Zero networks show `NO NETWORKS`. The header count is the total number found, which can be larger than three. On a 128x32 panel the same renderer uses a compact layout and draws only complete rows.

## Complete failure

If neither climate nor light has a usable reading, the display task shows the compact cat instead of the dashboard. The header and the blue description both say `RETRYING` or `UNAVAILABLE`. A later successful reading returns to the dashboard.

## Framebuffer previews

Host rendering can be exported to PBM framebuffers and enlarged nearest-neighbor PNGs. A dual-color preview paints lit pixels in rows 0–15 yellow and rows 16–63 blue. That coloring is a review aid. It is not written to the panel.

Preview images are generated outside the repository and are not committed. Host tests, previews, serial logs, and looking at the physical panel are separate checks.
