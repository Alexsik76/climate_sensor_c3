idf_component_register(SRCS "main.cpp" "aht30.cpp" "network.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES esp_wifi nvs_flash mqtt esp_event driver esp_netif)
