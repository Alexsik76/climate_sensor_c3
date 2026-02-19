#include "aht30.hpp"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

esp_err_t AHT30Sensor::init() {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = Config::I2C_SDA, // Беремо з конфігу
        .scl_io_num = Config::I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master = { .clk_speed = 100000 },
        .clk_flags = 0
    };
    
    esp_err_t err = i2c_param_config(i2c_port, &conf);
    if (err != ESP_OK) return err;
    
    err = i2c_driver_install(i2c_port, conf.mode, 0, 0, 0);
    if (err != ESP_OK) return err;
    
    vTaskDelay(pdMS_TO_TICKS(Config::AHT30_INIT_DELAY_MS));
    
    // Калібрація згідно даташиту AHT30
    uint8_t cal_cmd[] = {0xBE, 0x08, 0x00};
    err = i2c_master_write_to_device(i2c_port, addr, cal_cmd, sizeof(cal_cmd), pdMS_TO_TICKS(100));
    if (err != ESP_OK) return err;
    
    vTaskDelay(pdMS_TO_TICKS(Config::AHT30_CAL_DELAY_MS));
    return ESP_OK;
}

esp_err_t AHT30Sensor::read(float &temperature, float &humidity) {
    uint8_t cmd[] = {0xAC, 0x33, 0x00};
    uint8_t data[6] = {0};

    // Посилаємо команду
    esp_err_t err = i2c_master_write_to_device(i2c_port, addr, cmd, sizeof(cmd), pdMS_TO_TICKS(100));
    if (err != ESP_OK) return err;

    vTaskDelay(pdMS_TO_TICKS(Config::AHT30_MEASURE_DELAY_MS)); // Чекаємо вимірювання

    // Читаємо результат
    err = i2c_master_read_from_device(i2c_port, addr, data, sizeof(data), pdMS_TO_TICKS(100));
    if (err != ESP_OK) return err;

    // Конвертуємо
    uint32_t h_raw = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
    uint32_t t_raw = ((uint32_t)(data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];

    humidity = h_raw * 100.0 / 1048576.0;
    temperature = (t_raw * 200.0 / 1048576.0) - 50.0;
    return ESP_OK;
}

void AHT30Sensor::stop() {
    i2c_driver_delete(i2c_port);
}