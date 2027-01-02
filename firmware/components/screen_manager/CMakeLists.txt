idf_component_register(
    SRCS "screen_manager.c" "screen_task.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor oled status_screen cat_animation wifi_scan
    PRIV_REQUIRES esp_timer freertos log
)
