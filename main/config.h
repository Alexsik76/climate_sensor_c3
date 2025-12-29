#pragma once

namespace Config {
    // --- Ідентифікація ---
    constexpr char DEVICE_NAME[]    = "Livingroom Climate Sensor";  
    constexpr char DEVICE_ID[]      = "livingroom_c3_01";
    constexpr char HA_DISC_ID[]     = "livingroom_c3";
    constexpr char MQTT_TOPIC_BASE[]= "sensors/livingroom_c3";

    constexpr char MANUFACTURER[]   = "MyHome DIY";
    constexpr char MODEL[]          = "ESP32-C3 v1";
    constexpr char SW_VERSION[]     = "1.0.0";
    
    // --- Мережа (Static IP) ---
    // Це економить ~1.5 сек заряду батареї!
    constexpr char WIFI_IP[]        = "10.10.30.81";
    constexpr char WIFI_GATEWAY[]   = "10.10.30.1";
    constexpr char WIFI_NETMASK[]   = "255.255.255.0";
    
    constexpr char MQTT_BROKER_URI[]= "mqtt://10.10.1.10:1883";

    // --- Режим роботи ---
    constexpr int SLEEP_MINUTES     = 10;
    constexpr int I2C_SDA           = 5;
    constexpr int I2C_SCL           = 6;
    
    // --- Network Timeouts ---
    constexpr int WIFI_CONNECT_TIMEOUT_MS = 5000;
    constexpr int MQTT_CONNECT_TIMEOUT_MS = 5000;
    constexpr int MQTT_PUBLISH_DELAY_MS   = 500;
    constexpr int WIFI_TX_POWER           = 78;  // Max: 84 (20.5dBm)
    constexpr uint8_t WIFI_MAX_RETRY      = 5;
    
    // --- Sensor Timing ---
    constexpr int AHT30_MEASURE_DELAY_MS  = 80;  // Per AHT30 datasheet
    constexpr int AHT30_INIT_DELAY_MS     = 40;
    constexpr int AHT30_CAL_DELAY_MS      = 10;
    
    // --- Discovery ---
    constexpr int DISCOVERY_INTERVAL_WAKEUPS = 144;  // Every 24h (144 * 10min)
}