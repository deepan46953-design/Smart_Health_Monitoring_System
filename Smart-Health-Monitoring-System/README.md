# Smart Health Monitoring System

<p align="center">
  <strong>ESP32-based health monitoring prototype with local displays, cloud dashboard connectivity and emergency alerts.</strong>
</p>

<p align="center">
  🏆 <strong>1st Place — Hackathon</strong>
</p>

---

## Overview

**Smart Health Monitoring System** is an ESP32-based smart health-monitoring prototype designed to collect basic physiological and environmental readings, display system information locally, and send status or emergency notifications through connected services.

The prototype combines a MAX30102 pulse-sensing module, DHT11 temperature/humidity sensor, OLED and 16×2 LCD displays, a physical panic button, a buzzer, Wi-Fi/Blynk connectivity, and Bluetooth Serial communication.

> **Important prototype limitation:** In the supplied sketch, the heart-rate value is derived from beat detection but includes a fallback/smoothing simulation. The SpO₂ value is generated using `random()` and is **not a validated SpO₂ measurement**. The ECG-like waveform is a programmed illustrative waveform, not an ECG signal acquired from an ECG sensor. This project is an educational prototype, not a medical device and must not be used for diagnosis or treatment.

## Hackathon Achievement

- **Achievement:** First Place

Add your genuine project photographs and achievement certificate under `assets/` if you have permission to publish them.

## Features

- **Pulse sensing:** MAX30102 module with beat-detection logic.
- **Environmental monitoring:** DHT11 temperature and humidity readings.
- **Dual local displays:** SSD1306 OLED for the vitals interface and 16×2 I²C LCD for telemetry/status.
- **Emergency button:** Physical push button connected to the ESP32.
- **Audible alert:** Buzzer activation during emergency events.
- **Cloud dashboard:** Blynk virtual pins for readings, status and location text.
- **Bluetooth communication:** ESP32 Bluetooth Classic Serial output for caretaker alert messages.
- **Location integration:** Location URL can be supplied to Blynk through a phone automation workflow (MacroDroid in the prototype).

## Hardware Used

| Component | Purpose |
|---|---|
| ESP32 Dev Module (38-pin) | Main controller |
| MAX30102 | Optical pulse-sensing module |
| DHT11 | Temperature and humidity |
| 0.96-inch SSD1306 OLED | Local vitals display |
| 16×2 I²C LCD with PCF8574 backpack | Telemetry/status display |
| Push button | Manual emergency trigger |
| Buzzer | Audible alert |
| Jumper wires and suitable power supply | Connections and power |

## Wiring / Connection Diagram

![Clear ESP32 wiring diagram](assets/wiring-diagram.png)

## Project Visuals

### Pin Mapping

| Module | Module pin | ESP32 connection |
|---|---|---|
| MAX30102 | SDA | GPIO 21 |
| MAX30102 | SCL | GPIO 22 |
| MAX30102 | VCC / VIN | 3.3V, subject to breakout-board specification |
| MAX30102 | GND | GND |
| OLED SSD1306 | SDA | GPIO 21 |
| OLED SSD1306 | SCL | GPIO 22 |
| OLED SSD1306 | VCC | 3.3V, subject to module specification |
| OLED SSD1306 | GND | GND |
| DHT11 | DATA | GPIO 14 |
| DHT11 | VCC | Suitable supply for the module |
| DHT11 | GND | GND |
| 16×2 I²C LCD | SDA | GPIO 17 |
| 16×2 I²C LCD | SCL | GPIO 16 |
| 16×2 I²C LCD | VCC | Suitable supply for the LCD backpack |
| 16×2 I²C LCD | GND | GND |
| Push button | Terminal 1 | GPIO 4 |
| Push button | Terminal 2 | GND |
| Buzzer | Signal / + | GPIO 13 |
| Buzzer | GND / − | GND |

**I²C buses in the sketch**
- Bus 0: GPIO 21 (SDA) and GPIO 22 (SCL), shared by MAX30102 and OLED.
- Bus 1: GPIO 17 (SDA) and GPIO 16 (SCL), used by the 16×2 LCD.
- OLED address: `0x3C`.
- LCD address in the sketch: `0x27` (check your backpack address if it differs).

**Electrical safety:** Confirm the exact voltage requirements of each breakout board and LCD backpack before connecting power. Do not assume every LCD backpack or sensor board accepts 3.3V. Use a common ground. Check the buzzer's current requirement; use a suitable driver transistor if the buzzer exceeds the ESP32 GPIO's safe output capability. Never connect a 5V logic signal directly to an ESP32 GPIO.

## Software and Libraries

- Arduino IDE
- ESP32 board package for Arduino
- Blynk library (`BlynkSimpleEsp32`)
- MAX30105 library (used by the MAX30102-compatible module in this sketch)
- `heartRate.h` from the MAX3010x library
- Adafruit GFX Library
- Adafruit SSD1306 Library
- DHT sensor library
- ESP32 Bluetooth Serial support (included with the ESP32 Arduino core)

## Getting Started

1. Install Arduino IDE and add the ESP32 board package.
2. Install the libraries listed above using Arduino IDE Library Manager where available.
3. Open `SmartHealthMonitor.ino`.
4. Select the correct ESP32 board and serial port.
5. Set your own credentials in the configuration section (see below).
6. Check the wiring and I²C addresses.
7. Upload the sketch and open Serial Monitor at **115200 baud**.
8. Pair your phone with the Bluetooth device named `ESP32_Health_Monitor` and use a Bluetooth Serial Terminal app to view alert messages.
9. Configure the Blynk template, datastreams and virtual pins to match the sketch before expecting dashboard updates.

### Configure credentials safely

The repository sketch contains placeholders. Replace them locally with your own values:

```cpp
#define BLYNK_AUTH_TOKEN "YOUR_BLYNK_AUTH_TOKEN"

char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

const String CARETAKER_NUMBER = "YOUR_CARETAKER_NUMBER";
```

**Never commit real Wi-Fi passwords, Blynk tokens, personal phone numbers, API keys or private location data.** If a credential was previously exposed, revoke or regenerate it before using the project again.

## Blynk Virtual Pin Reference

The supplied sketch uses these virtual pins:

| Virtual pin | Purpose in sketch |
|---|---|
| V1 | Heart-rate display value |
| V2 | SpO₂ display value |
| V3 | Tracking enable/disable |
| V4 | Temperature |
| V5 | Humidity |
| V6 | Location URL / text |
| V7 | System status and alert messages |
| V8 | Location URL received from phone automation |
| V9 | Geofence alert trigger |

Create compatible datastreams and widgets in your Blynk template. The phone automation/location workflow is an external dependency and must be configured separately.

## Emergency Workflow

1. A geofence event received through the configured Blynk workflow, or a press of the physical emergency button, triggers the emergency handling logic.
2. The buzzer is activated.
3. The system updates the Blynk status when connected.
4. An alert message and location text are written to the ESP32 Bluetooth Serial output for a paired terminal app.

**Communication clarification:** The supplied sketch's `sendSMS()` and `makeEmergencyCall()` functions format and transmit text over Bluetooth Serial. They do not send a real cellular SMS or place a real telephone call. A phone app or separate cellular integration would be needed for those capabilities.

## Repository Structure

```text
The-Paradox-Smart-Health-Monitor/
├── SmartHealthMonitor.ino
├── README.md
├── LICENSE
└── assets/
    ├── wiring-diagram.png
    ├── project-photo.jpg
    └── hackathon-certificate.jpg
```

`project-photo.jpg` and `hackathon-certificate.jpg` are optional: add your own genuine photos/certificate only if you have permission to share them.

## Limitations and Future Improvements

- Replace simulated SpO₂ values with a validated signal-processing implementation and appropriate calibration/testing.
- Remove the simulated ECG waveform and use a dedicated ECG sensor if ECG acquisition is required.
- Validate pulse readings against a suitable reference device under controlled conditions.
- Add robust sensor error handling, reconnection logic and non-blocking emergency handling.
- Add a properly tested cellular notification path if real SMS/calls are required.
- Improve privacy, security and authentication for location and health-related data.

## Disclaimer

This is an educational hackathon prototype. It is **not a certified medical device**, and its readings must not be relied on for medical decisions, diagnosis, emergency triage or treatment. Sensor readings can be inaccurate due to motion, placement, hardware quality and software limitations.

## Author / Credits

Add your name, team members, college, and project links here before publishing.

- **Project:** Smart Health Monitoring System — Smart Health Monitoring System
- **Achievement:** 1st Place — Hackathon
- **Author:** Your Name
- **GitHub:** Your GitHub profile URL
- **LinkedIn:** Your LinkedIn profile URL
