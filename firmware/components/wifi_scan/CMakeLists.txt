idf_component_register(
    SRCS "wifi_scan.c" "wifi_discovery.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES nvs_flash esp_netif esp_event esp_wifi freertos log esp_timer
)
