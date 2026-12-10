idf_component_register(
    SRCS "main.c" "st7789.c" "wifi_sta.c" "http_client.c" "ui.c"
    INCLUDE_DIRS "."
    REQUIRES
        lvgl
        esp_timer
        esp_driver_gpio
        esp_driver_spi
        esp_event
        esp_http_client
        esp_netif
        esp_wifi
        nvs_flash
)
