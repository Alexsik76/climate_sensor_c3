/**
 * @file main.cpp
 * @brief ESP32-C3 Climate Sensor (AHT30 + MQTT Discovery + Deep Sleep)
 * @author Gemini & User
 * @version 2.0 (Stable ESP-IDF C++)
 */

#include <string>
#include <cstring>
#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "driver/i2c.h"
#include "mqtt_client.h"
#include "esp_sleep.h"

// ==========================================
//              КОНФІГУРАЦІЯ
// ==========================================

// --- WiFi & MQTT ---
#define WIFI_SSID       "IoT"
#define WIFI_PASS       "Lyedth17"
#define MQTT_BROKER_URI "mqtt://10.10.1.10:1883"
#define MQTT_USER       "mqtt_user"
#define MQTT_PASS       "Lyedth24!"

// --- Пристрій ---
// Змінюйте ці define для кожного нового датчика!
#define DEVICE_ID       "kitchen_sensor_01"      // Унікальний ID в залізі
#define DEVICE_NAME     "Kitchen Climate Sensor" // Красива назва
#define TOPIC_BASE      "sensors/kitchen_c3"     // Базовий топік MQTT
#define HA_DISC_ID      "kitchen_c3"             // ID для Home Assistant Discovery

// --- Залізо ---
#define I2C_SDA_PIN     5
#define I2C_SCL_PIN     4
#define SLEEP_DURATION_MIN 10

// ==========================================
//              СИСТЕМНІ ЗМІННІ
// ==========================================
static const char *TAG = "MAIN";
static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0
#define MQTT_CONNECTED_BIT BIT1

// ==========================================
//           КЛАС: I2C ДАТЧИК (AHT30)
// ==========================================
class AHT30Sensor {
private:
    const uint8_t addr = 0x38;
    const i2c_port_t i2c_port = I2C_NUM_0;

public:
    esp_err_t init() {
        i2c_config_t conf = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = I2C_SDA_PIN,
            .scl_io_num = I2C_SCL_PIN,
            .sda_pullup_en = GPIO_PULLUP_ENABLE,
            .scl_pullup_en = GPIO_PULLUP_ENABLE,
        };
        conf.master.clk_speed = 100000;
        i2c_param_config(i2c_port, &conf);
        return i2c_driver_install(i2c_port, conf.mode, 0, 0, 0);
    }

    esp_err_t read(float &temperature, float &humidity) {
        uint8_t cmd[] = {0xAC, 0x33, 0x00};
        uint8_t data[6] = {0};

        // 1. Посилаємо команду вимірювання
        esp_err_t err = i2c_master_write_to_device(i2c_port, addr, cmd, sizeof(cmd), pdMS_TO_TICKS(100));
        if (err != ESP_OK) return err;

        // 2. Чекаємо 80мс (за даташитом)
        vTaskDelay(pdMS_TO_TICKS(80));

        // 3. Читаємо результат
        err = i2c_master_read_from_device(i2c_port, addr, data, sizeof(data), pdMS_TO_TICKS(100));
        if (err != ESP_OK) return err;

        // 4. Конвертуємо (Формули з даташиту AHT30)
        uint32_t h_raw = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
        uint32_t t_raw = ((uint32_t)(data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];

        humidity = h_raw * 100.0 / 1048576.0;
        temperature = (t_raw * 200.0 / 1048576.0) - 50.0;

        return ESP_OK;
    }

    void stop() {
        i2c_driver_delete(i2c_port);
    }
};

// ==========================================
//           КЛАС: МЕРЕЖА (WiFi + MQTT)
// ==========================================
class NetworkManager {
private:
    esp_mqtt_client_handle_t mqtt_client = nullptr;

    // Статичний обробник подій (C-style callback wrapper)
    static void event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
        if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
            // ВАЖЛИВО: Встановлюємо максимальну потужність передавача!
            // 78 * 0.25dBm = 19.5dBm
            esp_wifi_set_max_tx_power(78); 
            esp_wifi_connect();
        } 
        else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
            ESP_LOGW(TAG, "WiFi Disconnected. Retrying...");
            esp_wifi_connect(); // Агресивний реконнект
        } 
        else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
            ESP_LOGI(TAG, "WiFi Connected! IP acquired.");
            xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    }

    static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
        if (event_id == MQTT_EVENT_CONNECTED) {
            ESP_LOGI(TAG, "MQTT Connected to Broker");
            xEventGroupSetBits(s_wifi_event_group, MQTT_CONNECTED_BIT);
        }
    }

public:
    void initWiFi() {
        s_wifi_event_group = xEventGroupCreate();
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        esp_netif_create_default_wifi_sta();

        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&cfg));

        // Реєструємо обробники
        ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL, NULL));
        ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL, NULL));

        wifi_config_t wifi_config = {};
        strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);
        strcpy((char*)wifi_config.sta.password, WIFI_PASS);
        wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
        ESP_ERROR_CHECK(esp_wifi_start());
    }

    bool initMQTT() {
        esp_mqtt_client_config_t mqtt_cfg = {};
        mqtt_cfg.broker.address.uri = MQTT_BROKER_URI;
        mqtt_cfg.credentials.username = MQTT_USER;
        mqtt_cfg.credentials.authentication.password = MQTT_PASS;
        
        mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
        esp_mqtt_client_register_event(mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
        
        if (esp_mqtt_client_start(mqtt_client) != ESP_OK) return false;
        
        // Чекаємо на з'єднання 10 секунд
        EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, MQTT_CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(10000));
        return (bits & MQTT_CONNECTED_BIT);
    }

    void sendDiscovery() {
        char payload[512];
        char topic[128];

        // 1. Temperature Config
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s_t/config", HA_DISC_ID);
        snprintf(payload, sizeof(payload), 
            "{\"name\":\"Temperature\",\"state_topic\":\"%s/temp\",\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"unique_id\":\"%s_temp\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"Voronoi C3 IDF\",\"manufacturer\":\"HomeLab\"}}",
            TOPIC_BASE, HA_DISC_ID, DEVICE_ID, DEVICE_NAME);
        esp_mqtt_client_publish(mqtt_client, topic, payload, 0, 1, 1);

        // 2. Humidity Config
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s_h/config", HA_DISC_ID);
        snprintf(payload, sizeof(payload), 
            "{\"name\":\"Humidity\",\"state_topic\":\"%s/humid\",\"unit_of_measurement\":\"%%\",\"device_class\":\"humidity\",\"unique_id\":\"%s_hum\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"Voronoi C3 IDF\",\"manufacturer\":\"HomeLab\"}}",
            TOPIC_BASE, HA_DISC_ID, DEVICE_ID, DEVICE_NAME);
        esp_mqtt_client_publish(mqtt_client, topic, payload, 0, 1, 1);
    }

    void sendData(float temp, float hum) {
        char val[16];
        char topic[64];

        // Temp
        snprintf(val, sizeof(val), "%.2f", temp);
        snprintf(topic, sizeof(topic), "%s/temp", TOPIC_BASE);
        esp_mqtt_client_publish(mqtt_client, topic, val, 0, 1, 1);

        // Humid
        snprintf(val, sizeof(val), "%.2f", hum);
        snprintf(topic, sizeof(topic), "%s/humid", TOPIC_BASE);
        esp_mqtt_client_publish(mqtt_client, topic, val, 0, 1, 1);

        // Status
        snprintf(topic, sizeof(topic), "%s/status", TOPIC_BASE);
        esp_mqtt_client_publish(mqtt_client, topic, "online", 0, 1, 1);
        
        // Даємо час на відправку з буферу
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    
    void stop() {
        if(mqtt_client) esp_mqtt_client_stop(mqtt_client);
        esp_wifi_stop();
    }
};

// ==========================================
//           ГОЛОВНА ПРОГРАМА
// ==========================================
extern "C" void app_main(void) {
    // 1. Init NVS (Critical for WiFi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Wake Up! Device: %s", DEVICE_NAME);

    // 2. Вимірювання (поки піднімається радіо, економимо час)
    AHT30Sensor sensor;
    ESP_ERROR_CHECK(sensor.init());
    
    float temp = 0, hum = 0;
    esp_err_t sensor_status = sensor.read(temp, hum);
    
    if (sensor_status == ESP_OK) {
        ESP_LOGI(TAG, "Sensor Read: T=%.2f, H=%.2f", temp, hum);
    } else {
        ESP_LOGE(TAG, "Sensor Failed!");
    }
    sensor.stop(); // I2C більше не потрібен

    // 3. Мережа
    NetworkManager network;
    network.initWiFi();

    // Чекаємо на IP (макс 10 сек)
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(10000));

    if (bits & WIFI_CONNECTED_BIT) {
        if (network.initMQTT()) {
            network.sendDiscovery(); // Авто-налаштування в HA
            if (sensor_status == ESP_OK) {
                network.sendData(temp, hum);
            }
        } else {
            ESP_LOGE(TAG, "MQTT Failed");
        }
    } else {
        ESP_LOGE(TAG, "WiFi Failed");
    }

    network.stop();

    // 4. Глибокий сон
    ESP_LOGI(TAG, "Going to Sleep for %d mins", SLEEP_DURATION_MIN);
    esp_deep_sleep(SLEEP_DURATION_MIN * 60 * 1000000ULL);
}