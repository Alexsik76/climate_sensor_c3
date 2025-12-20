#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Підключаємо наші нові модулі
#include "config.h"
#include "aht30.hpp"
#include "network.hpp"

static const char *TAG = "MAIN";

extern "C" void app_main(void) {
    // 1. Ініціалізація NVS (потрібно для Wi-Fi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Wake Up! Device: %s", Config::DEVICE_NAME);

    // 2. Вимірювання (швидко)
    AHT30Sensor sensor;
    ESP_ERROR_CHECK(sensor.init());
    
    float temp = 0, hum = 0;
    esp_err_t sensor_status = sensor.read(temp, hum);
    
    if (sensor_status == ESP_OK) {
        ESP_LOGI(TAG, "Read Success: T=%.2f, H=%.2f", temp, hum);
    } else {
        ESP_LOGE(TAG, "Sensor Failed!");
    }
    sensor.stop(); 

    // 3. Мережа (лише якщо є що відправляти)
    if (sensor_status == ESP_OK) {
        NetworkManager network;
        network.initWiFi();

        if (network.initMQTT()) {
            network.sendDiscovery(); 
            network.sendData(temp, hum);
        } else {
            ESP_LOGE(TAG, "MQTT Connection Failed");
        }
        network.stop();
    }

    // 4. Сон
    ESP_LOGI(TAG, "Sleep for %d min", Config::SLEEP_MINUTES);
    esp_deep_sleep(Config::SLEEP_MINUTES * 60 * 1000000ULL);
}