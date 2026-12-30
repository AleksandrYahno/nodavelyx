idf_component_register(
    SRCS "sensor_dht11.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor
    PRIV_REQUIRES esp_driver_gpio esp_timer freertos log
)
