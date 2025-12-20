idf_component_register(SRCS "main.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES esp_wifi nvs_flash mqtt esp_event driver esp_netif)
