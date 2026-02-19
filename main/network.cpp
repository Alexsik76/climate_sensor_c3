#include "network.hpp"
#include "secrets.h" // Тут паролі
#include "config.h"  // Тут налаштування
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_netif.h"
#include <cstring>

static const char *TAG = "NET";

// --- Колбеки (Static methods implementation) ---
void NetworkManager::wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    NetworkManager* self = (NetworkManager*)arg; // Отримуємо вказівник на наш клас

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_set_max_tx_power(Config::WIFI_TX_POWER);
        esp_wifi_connect();
    } 
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (self->wifi_retry_count < Config::WIFI_MAX_RETRY) {
            self->wifi_retry_count++;
            ESP_LOGW(TAG, "WiFi Disconnected. Retry %d/%d", self->wifi_retry_count, Config::WIFI_MAX_RETRY);
            esp_wifi_connect();
        } else {
            ESP_LOGE(TAG, "WiFi failed after %d attempts", Config::WIFI_MAX_RETRY);
        }
    } 
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "WiFi Connected! IP acquired.");
        xEventGroupSetBits(self->wifi_event_group, self->WIFI_CONNECTED_BIT);
    }
}

void NetworkManager::mqtt_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    NetworkManager* self = (NetworkManager*)arg;
    if (event_id == MQTT_EVENT_CONNECTED) {
        ESP_LOGI(TAG, "MQTT Connected");
        xEventGroupSetBits(self->wifi_event_group, self->MQTT_CONNECTED_BIT);
    }
}

// --- Методи класу ---
void NetworkManager::initWiFi() {
    wifi_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();

    // Static IP Setup
    esp_netif_dhcpc_stop(netif);
    esp_netif_ip_info_t ip_info;
    esp_netif_str_to_ip4(Config::WIFI_IP, &ip_info.ip);
    esp_netif_str_to_ip4(Config::WIFI_GATEWAY, &ip_info.gw);
    esp_netif_str_to_ip4(Config::WIFI_NETMASK, &ip_info.netmask);
    esp_netif_set_ip_info(netif, &ip_info);

    // DNS Setup (Required for Static IP to resolve hostnames like ha.lan)
    esp_netif_dns_info_t dns_info = {};
    esp_netif_str_to_ip4(Config::WIFI_DNS, &dns_info.ip.u_addr.ip4);
    dns_info.ip.type = ESP_IPADDR_TYPE_V4;
    ESP_ERROR_CHECK(esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns_info));

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Реєструємо хендлери і передаємо "this" (self) як аргумент
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, this, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, this, NULL));

    wifi_config_t wifi_config = {};
    strcpy((char*)wifi_config.sta.ssid, Secrets::WIFI_SSID);
    strcpy((char*)wifi_config.sta.password, Secrets::WIFI_PASS);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

bool NetworkManager::initMQTT() {
    EventBits_t wifi_bits = xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(Config::WIFI_CONNECT_TIMEOUT_MS));
    if (!(wifi_bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGE(TAG, "Cannot start MQTT: No WiFi!");
        return false;
    }
    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.uri = Config::MQTT_BROKER_URI;
    mqtt_cfg.credentials.username = Secrets::MQTT_USER;
    mqtt_cfg.credentials.authentication.password = Secrets::MQTT_PASS;
    
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    // Передаємо "this" в mqtt callback
    esp_mqtt_client_register_event(mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, this);
    
    if (esp_mqtt_client_start(mqtt_client) != ESP_OK) return false;
    
    // Чекаємо на MQTT з'єднання
    EventBits_t bits = xEventGroupWaitBits(wifi_event_group, MQTT_CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(Config::MQTT_CONNECT_TIMEOUT_MS));
    return (bits & MQTT_CONNECTED_BIT);
}

void NetworkManager::sendDiscovery() {
    char payload[768];
    char topic[128];

    // Temperature Config
    snprintf(topic, sizeof(topic), "homeassistant/sensor/%s_t/config", Config::HA_DISC_ID);
    snprintf(payload, sizeof(payload), 
        "{\"name\":\"Temperature\",\"state_topic\":\"%s/temp\",\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"expire_after\":%d,\"unique_id\":\"%s_temp\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"%s\",\"manufacturer\":\"%s\"}}",
        Config::MQTT_TOPIC_BASE, 
        Config::SLEEP_MINUTES * 60 * 3,
        Config::HA_DISC_ID, 
        Config::DEVICE_ID, 
        Config::DEVICE_NAME,
        Config::MODEL,
        Config::MANUFACTURER
    );
    int msg_id = esp_mqtt_client_publish(mqtt_client, topic, payload, 0, 1, 1);
    if (msg_id < 0) ESP_LOGE(TAG, "Failed to publish temperature discovery");

    // Humidity Config
    snprintf(topic, sizeof(topic), "homeassistant/sensor/%s_h/config", Config::HA_DISC_ID);
    snprintf(payload, sizeof(payload), 
        "{\"name\":\"Humidity\",\"state_topic\":\"%s/humid\",\"unit_of_measurement\":\"%%\",\"device_class\":\"humidity\",\"expire_after\":%d,\"unique_id\":\"%s_hum\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"%s\",\"manufacturer\":\"%s\"}}",
        Config::MQTT_TOPIC_BASE, 
        Config::SLEEP_MINUTES * 60 * 3,
        Config::HA_DISC_ID, 
        Config::DEVICE_ID, 
        Config::DEVICE_NAME,
        Config::MODEL,
        Config::MANUFACTURER
    );
    esp_mqtt_client_publish(mqtt_client, topic, payload, 0, 1, 1);
}

void NetworkManager::sendData(float temp, float hum) {
    char val[16];
    char topic[64];

    snprintf(val, sizeof(val), "%.2f", temp);
    snprintf(topic, sizeof(topic), "%s/temp", Config::MQTT_TOPIC_BASE);
    if (esp_mqtt_client_publish(mqtt_client, topic, val, 0, 1, 1) < 0) {
        ESP_LOGE(TAG, "Failed to publish temperature");
    }

    snprintf(val, sizeof(val), "%.2f", hum);
    snprintf(topic, sizeof(topic), "%s/humid", Config::MQTT_TOPIC_BASE);
    if (esp_mqtt_client_publish(mqtt_client, topic, val, 0, 1, 1) < 0) {
        ESP_LOGE(TAG, "Failed to publish humidity");
    }

    snprintf(topic, sizeof(topic), "%s/status", Config::MQTT_TOPIC_BASE);
    esp_mqtt_client_publish(mqtt_client, topic, "online", 0, 1, 1);
}

void NetworkManager::sendMetrics(uint64_t active_time_ms, float chip_temp) {
    char topic[64], value[32];
    
    // Час активності (для діагностики)
    snprintf(topic, sizeof(topic), "%s/metrics/active_time", Config::MQTT_TOPIC_BASE);
    snprintf(value, sizeof(value), "%llu", active_time_ms);
    esp_mqtt_client_publish(mqtt_client, topic, value, 0, 1, 1);
    
    // Температура чіпа
    snprintf(topic, sizeof(topic), "%s/metrics/chip_temp", Config::MQTT_TOPIC_BASE);
    snprintf(value, sizeof(value), "%.1f", chip_temp);
    esp_mqtt_client_publish(mqtt_client, topic, value, 0, 1, 1);
}

void NetworkManager::sendLog(const char* level, const char* message) {
    if (!mqtt_client) return;

    char topic[128];
    char payload[256];

    snprintf(topic, sizeof(topic), "%s/log", Config::MQTT_TOPIC_BASE);
    snprintf(payload, sizeof(payload), "{\"level\":\"%s\",\"msg\":\"%s\"}", level, message);

    esp_mqtt_client_publish(mqtt_client, topic, payload, 0, 1, 0);
}

void NetworkManager::stop() {
    // Cleanup MQTT
    if(mqtt_client) {
        esp_mqtt_client_stop(mqtt_client);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = nullptr;
    }
    
    // Cleanup WiFi
    esp_wifi_stop();
    
    // Cleanup EventGroup (FIX MEMORY LEAK)
    if(wifi_event_group) {
        vEventGroupDelete(wifi_event_group);
        wifi_event_group = nullptr;
    }
}