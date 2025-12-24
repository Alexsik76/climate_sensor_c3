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
}