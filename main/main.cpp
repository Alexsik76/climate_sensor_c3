#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/temperature_sensor.h"
#include "esp_timer.h"

// Підключаємо наші нові модулі
#include "config.h"
#include "aht30.hpp"
#include "network.hpp"

static const char *TAG = "MAIN";

// RTC Memory для збереження між deep sleep
RTC_DATA_ATTR static uint16_t wake_count = 0;

// Функція отримання температури чіпа ESP32-C3
float getChipTemperature() {
    temperature_sensor_config_t temp_sensor = {
        .range_min = 10,
        .range_max = 50,
        .clk_src = TEMPERATURE_SENSOR_CLK_SRC_DEFAULT,
        .flags = {},
    };
    temperature_sensor_handle_t temp_handle = NULL;
    
    if (temperature_sensor_install(&temp_sensor, &temp_handle) != ESP_OK) return -999.0;
    if (temperature_sensor_enable(temp_handle) != ESP_OK) {
        temperature_sensor_uninstall(temp_handle);
        return -999.0;
    }
    
    float tsens_value;
    temperature_sensor_get_celsius(temp_handle, &tsens_value);

    temperature_sensor_disable(temp_handle);
    temperature_sensor_uninstall(temp_handle);
    
    return tsens_value;
}

extern "C" void app_main(void) {
    uint64_t start_time = esp_timer_get_time();

    // Give time for USB Serial/JTAG to connect
    // vTaskDelay(pdMS_TO_TICKS(5000));
    
    // 1. Ініціалізація NVS (потрібно для Wi-Fi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    wake_count++;
    ESP_LOGI(TAG, "Wake Up #%d! Device: %s", wake_count, Config::DEVICE_NAME);

    // 2. Вимірювання (швидко)
    AHT30Sensor sensor;
    esp_err_t init_status = sensor.init();
    if (init_status != ESP_OK) {
        ESP_LOGE(TAG, "Sensor init failed: 0x%x. Going to sleep...", init_status);
        // vTaskDelay(pdMS_TO_TICKS(5000));
        // esp_deep_sleep(Config::SLEEP_MINUTES * 60 * 1000000ULL);
    }
    
    float temp = -999.0, hum = -999.0;
    esp_err_t sensor_status = ESP_FAIL;
    
    if (init_status == ESP_OK) {
        sensor_status = sensor.read(temp, hum);
    }
    sensor.stop();

    ESP_LOGI(TAG, "Sensor read status code: 0x%x", sensor_status);

    // 3. Температура чіпа (для аналізу охолодження)
    float chip_temp = getChipTemperature();
    if (chip_temp > -999.0) {
        ESP_LOGI(TAG, "Chip temp: %.1f°C", chip_temp);
    }

    // 4. Мережа (лише якщо є що відправляти)
    NetworkManager network;
    network.initWiFi();

    if (network.initMQTT()) {
        // Discovery лише раз на добу (економія трафіку)
        if (wake_count % Config::DISCOVERY_INTERVAL_WAKEUPS == 1) {
            ESP_LOGI(TAG, "Sending discovery messages");
            network.sendDiscovery();
        }
        
       if (init_status != ESP_OK) {
            char err_buf[64];
            snprintf(err_buf, sizeof(err_buf), "I2C Init Error: 0x%x", init_status);
            network.sendLog("ERROR", err_buf);
        } else if (sensor_status != ESP_OK) {
            char err_buf[64];
            snprintf(err_buf, sizeof(err_buf), "Sensor Read Error: 0x%x", sensor_status);
            network.sendLog("ERROR", err_buf);
        } else {
            network.sendData(temp, hum);
        }
        
        // Метрики для діагностики
        uint64_t active_time = (esp_timer_get_time() - start_time) / 1000;
        network.sendMetrics(active_time, chip_temp);
        
        ESP_LOGI(TAG, "Active time: %llums", active_time);
        vTaskDelay(pdMS_TO_TICKS(Config::MQTT_PUBLISH_DELAY_MS));
    } else {
        ESP_LOGE(TAG, "MQTT Connection Failed");
        vTaskDelay(pdMS_TO_TICKS(Config::MQTT_PUBLISH_DELAY_MS));
    }
    network.stop();

    // 5. Сон
    ESP_LOGI(TAG, "Sleep for %d min", Config::SLEEP_MINUTES);
    esp_deep_sleep(Config::SLEEP_MINUTES * 60 * 1000000ULL);
}