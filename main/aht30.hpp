#pragma once
#include "esp_err.h"
#include "driver/i2c.h"

class AHT30Sensor {
private:
    const uint8_t addr = 0x38;
    const i2c_port_t i2c_port = I2C_NUM_0;

public:
    esp_err_t init();
    esp_err_t read(float &temperature, float &humidity);
    void stop();
};