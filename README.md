# SYNC5 – Smart BLDC Ceiling Fan Automation

A dual-node ambient temperature & humidity-controlled smart BLDC ceiling fan prototype built by **Team SYNC5** for **ATOM QUEST 2026** (Round 2 Qualifier & Round 3 Final Prototype Submission).

## Demo Video
Watch the working prototype demonstration on YouTube:
**[SYNC5 – Smart BLDC Ceiling Fan Prototype | ATOM QUEST 2026 Demo](https://youtu.be/0yl7NFgYHRg)**

## Project Overview
Instead of relying on manual speed changes or ceiling-level temperature readings, this system separates sensing from actuation:
* **Sensing / Wall Remote Node (ESP32-C3):** Reads breathing-level ambient temperature and humidity via an **SHT40** sensor, displays status on an **SSD1306 OLED**, enters deep sleep between intervals, and transmits commands over encrypted **ESP-NOW**.
* **Fan Controller Node (ESP32 Classic):** Receives wireless packets, drives the **BLDC motor** via **ESC / PWM** with smooth soft-ramping, supports IR manual override, and includes failsafe fallback logic.

## Hardware Stack
* **Microcontrollers:** ESP32 Type-C (Controller) & ESP32-C3 Mini (Wall Remote)
* **Sensor:** SHT40 Temperature & Humidity Sensor (I2C)
* **Display:** SSD1306 128×64 OLED Display (I2C)
* **Motor & Drive:** BLDC Motor (A2212 / RS 2212) + Electronic Speed Controller (ESC)
* **Power:** 5200mAh LiPo / 18650 Battery Pack

## Repository Structure
* `firmware/sync5_smart_fan/sync5_smart_fan.ino` — Unified dual-node firmware (ESP32-C3 remote + ESP32 controller over encrypted ESP-NOW)
* `firmware/esc_bldc_prototype/esc_bldc_prototype.ino` — Single-node ESC + BLDC prototype integrating SHT40 sensing, OLED UI, hysteresis control, and failsafe speed ramp
* `test_codes/i2c_scanner/i2c_scanner.ino` — I2C bus pull-up and address scanner diagnostic sketch (`0x3C` OLED, `0x44` SHT40)
* `test_codes/sht40_oled_monitor/sht40_oled_monitor.ino` — Standalone SHT40 + SSD1306 OLED monitoring test sketch
* `docs/` — Hardware prototype photos and schematics

## I2C Pin Mapping (ESP32)
| Pin | Function |
| :--- | :--- |
| `GPIO 21` | I2C SDA (SHT40 & OLED) |
| `GPIO 22` | I2C SCL (SHT40 & OLED) |
| `GPIO 18` | ESC PWM Signal (Single-node prototype) |

## Team SYNC5
* Mahathi (SASTRA Deemed to be University )
* Suthan (SASTRA Deemed to be University )
* Ariyan (SASTRA Deemed to be University )
* Sudharshana (SASTRA Deemed to be University )
* Kumaran (Saranathan Engineering College)
