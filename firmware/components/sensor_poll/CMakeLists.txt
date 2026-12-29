idf_component_register(
    SRCS "sensor_poll.c"
    INCLUDE_DIRS "include"
    REQUIRES sensor
    PRIV_REQUIRES freertos log
)
