#pragma once
#include "mqtt_client.h"
#include "esp_event.h"
#include "freertos/event_groups.h"

class NetworkManager {
private:
    esp_mqtt_client_handle_t mqtt_client = nullptr;
    EventGroupHandle_t wifi_event_group;
    const int WIFI_CONNECTED_BIT = BIT0;
    const int MQTT_CONNECTED_BIT = BIT1;

    // Статичні колбеки потрібні для ESP-IDF API
    static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    static void mqtt_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

public:
    void initWiFi();
    bool initMQTT();
    void sendDiscovery();
    void sendData(float temp, float hum);
    void stop();
};