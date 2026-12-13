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

Settings live in two files in `main/`:

- `config.h` (in git): device identity and network settings. The per-device values (name, IDs, MQTT topic, static IP) are selected at build time, see [Devices](#devices). The shared values are:
  - `WIFI_GATEWAY`, `WIFI_NETMASK`, `WIFI_DNS`: static IP settings (the static IP saves ~1.5 s of Wi-Fi connection time per wake-up).
  - `MQTT_BROKER_URI`: the broker by host name, e.g. `mqtt://ha.vm:1883` (resolved through `WIFI_DNS`).
  - `SLEEP_MINUTES`: deep sleep interval (default 10).
  - `I2C_SDA`, `I2C_SCL`: sensor pins (default 5 and 4).
  - Wi-Fi/MQTT timeouts, sensor timing and the Home Assistant discovery interval.
- `secrets.h` (**not** in git): Wi-Fi and MQTT credentials, see below.

## 🔐 Secrets and MQTT authentication

`main/secrets.h` is listed in `.gitignore` and is never committed. Create it by hand before the first build:

``` c++
#pragma once
namespace Secrets {
    constexpr char WIFI_SSID[] = "YOUR_WIFI_SSID";
    constexpr char WIFI_PASS[] = "YOUR_WIFI_PASSWORD";
    constexpr char MQTT_USER[] = "YOUR_MQTT_USER";
    constexpr char MQTT_PASS[] = "YOUR_MQTT_PASSWORD";
}
```

The firmware always sends `MQTT_USER` and `MQTT_PASS` when it connects to the broker. The broker (the Home Assistant Mosquitto add-on) does not accept anonymous connections and checks the user name and password against Home Assistant users. Create a separate Home Assistant user for the sensors (not an administrator) and put its credentials in `secrets.h`. With wrong or missing credentials the log shows `mqtt_client: Connection refused, not authorized` and no data reaches Home Assistant.

## Devices

One source tree builds firmware for each physical sensor; the device is chosen at build time (see `main/config.h`):

| `DEVICE` | Name | Static IP | MQTT topic |
|---|---|---|---|
| `LIVING_ROOM` | Living Room Climate Sensor | 10.10.30.82 | `sensors/living_room_c3` |
| `OFFICE` | Office Climate Sensor | 10.10.30.83 | `sensors/office_c3` |

``` bash
idf.py -B build-office -DDEVICE=OFFICE -p /dev/ttyACM0 flash monitor
```

The board sleeps most of the time and its USB port disappears while it sleeps: hold BOOT, plug in USB (or press RESET), release BOOT, then flash. Press RESET after flashing.

## 🔨 Build & Flash

This project uses the Espressif IoT Development Framework (ESP-IDF) v5.5. The device must be chosen with `-DDEVICE=LIVING_ROOM` or `-DDEVICE=OFFICE`; without it the build stops with an error. Use a separate build directory per device:

``` bash
# Build
idf.py -B build-living-room -DDEVICE=LIVING_ROOM build

# Flash and watch the log
idf.py -B build-living-room -DDEVICE=LIVING_ROOM -p /dev/ttyACM0 flash monitor
```

Without a local ESP-IDF install, use the official Docker image (the container is removed when it exits):

``` bash
docker run --rm -it -u $(id -u):$(id -g) -e HOME=/tmp \
  -v "$PWD":/project -w /project \
  --device=/dev/ttyACM0 --group-add $(stat -c %g /dev/ttyACM0) \
  espressif/idf:v5.5.3 \
  idf.py -B build-office -DDEVICE=OFFICE -p /dev/ttyACM0 flash
```

The board is in deep sleep most of the time, and its USB port (`/dev/ttyACM0`) disappears while it sleeps. To flash: hold BOOT, press and release RESET (or plug in USB), release BOOT, then flash. After flashing, press RESET (without BOOT) to start the new firmware. Only one program may have the port open at a time: a second serial monitor breaks flashing and makes the board reset.

## 📊 Home Assistant Integration

Once the device connects to MQTT, it publishes discovery messages (`homeassistant/sensor/<HA_DISC_ID>_t/config` and `..._h/config`), and Home Assistant creates a device named after `DEVICE_NAME` with two entities, Temperature and Humidity. Values are published (retained) to `<MQTT_TOPIC_BASE>/temp` and `<MQTT_TOPIC_BASE>/humid`, plus `status`, `metrics/active_time` and `metrics/chip_temp`.
