# ESP32-C3 Low-Power Climate Sensor

A highly optimized, low-power temperature and humidity sensor node built with ESP-IDF (C++). Designed for battery operation with deep sleep support and native Home Assistant integration via MQTT Discovery.

## 🚀 Key Features

Low Power Consumption: Utilizes ESP32 Deep Sleep (default: 10 min intervals).

Fast Connection: Uses Static IP to significantly reduce Wi-Fi connection time (saving battery).

Home Assistant Ready: Automatic discovery via MQTT (no YAML configuration needed in HA).

Lightweight: Direct JSON payload construction without heavy libraries.

## 🛠 Hardware

Microcontroller: ESP32-C3 (e.g., SuperMini, DevKit).

Sensor: I2C Temperature & Humidity Sensor (configured on pins SDA:5, SCL:4).

Power: Li-ion battery / LiFePO4.

## ⚙️ Configuration

The project uses a config.h file for network and device settings.

Create a config.h file in the main directory.

Define your settings:

``` c++
namespace Config {
    // Device Info
    constexpr char DEVICE_NAME[]    = "Kitchen Sensor";
    constexpr char MQTT_TOPIC_BASE[]= "sensors/kitchen";

    // Network (Static IP is recommended for battery life)
    constexpr char WIFI_SSID[]      = "YOUR_WIFI_SSID";
    constexpr char WIFI_PASS[]      = "YOUR_WIFI_PASSWORD";
    constexpr char WIFI_IP[]        = "192.168.1.50";
    
    // MQTT
    constexpr char MQTT_BROKER_URI[]= "mqtt://192.168.1.10:1883";
    
    // Settings
    constexpr int SLEEP_MINUTES     = 10;
}
```

## 🔨 Build & Flash

This project uses the Espressif IoT Development Framework (ESP-IDF).

``` bash
# Build the project
idf.py build

# Flash to the device (replace /dev/ttyUSB0 with your port)
idf.py -p /dev/ttyUSB0 flash monitor
```

## 📊 Home Assistant Integration

Once the device connects to MQTT, two entities will be automatically created in Home Assistant:

sensor.kitchen_c3_temperature

sensor.kitchen_c3_humidity
