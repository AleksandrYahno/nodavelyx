idf_component_register(
    SRCS "sensor_light.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor
    PRIV_REQUIRES esp_driver_gpio
)
