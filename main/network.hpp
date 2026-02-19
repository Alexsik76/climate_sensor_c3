#pragma once
#include "mqtt_client.h"
#include "esp_event.h"
#include "freertos/event_groups.h"

class NetworkManager {
private:
    esp_mqtt_client_handle_t mqtt_client = nullptr;
    EventGroupHandle_t wifi_event_group = nullptr;
    const int WIFI_CONNECTED_BIT = BIT0;
    const int MQTT_CONNECTED_BIT = BIT1;
    uint8_t wifi_retry_count = 0;

    // Статичні колбеки потрібні для ESP-IDF API
    static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    static void mqtt_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

public:
    NetworkManager() : mqtt_client(nullptr), wifi_event_group(nullptr), wifi_retry_count(0) {}
    ~NetworkManager() { stop(); }
    
    void initWiFi();
    bool initMQTT();
    void sendDiscovery();
    void sendData(float temp, float hum);
    void sendMetrics(uint64_t active_time_ms, float chip_temp);
    void sendLog(const char* level, const char* message);
    void stop();
};