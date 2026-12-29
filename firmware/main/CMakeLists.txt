idf_component_register(
    SRCS "app_main.c"
    PRIV_REQUIRES esp_app_format esp_common esp_hw_support log spi_flash sensor sensor_sim sensor_poll
)
