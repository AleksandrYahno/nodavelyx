idf_component_register(
    SRCS "app_main.c"
    PRIV_REQUIRES esp_app_format esp_common esp_hw_support log spi_flash board sensor sensor_light sensor_dht11 sensor_poll oled status_screen screen_manager wifi_scan
)
