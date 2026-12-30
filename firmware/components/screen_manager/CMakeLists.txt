idf_component_register(
    SRCS "screen_manager.c" "screen_task.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor oled status_screen
    PRIV_REQUIRES cat_animation esp_timer freertos log
)
