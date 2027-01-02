idf_component_register(
    SRCS "status_screen.c" "wifi_connection.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor oled wifi_scan
)
