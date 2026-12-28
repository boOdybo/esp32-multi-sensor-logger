# ESP32 Multi-Sensor Logger

![Technical overview: ESP32 Multi-Sensor Logger](readme-assets/overview.svg)

**Distributed temperature/humidity acquisition + SD logging**

An ESP32 prototype for collecting environmental readings across multiple wired sensor buses and presenting the results on a local dashboard. Demonstrates addressing, acquisition, CSV persistence and a compact embedded web interface.

[**Open the interactive browser preview →**](https://boodybo.github.io/esp32-multi-sensor-logger/) · [Preview source](docs/index.html)

> [!NOTE]
> **Browser preview only.** It does not communicate with physical hardware.

## 01 · System flow

The source organizes sensor input into addressed channels and presents values through SD-backed CSV and local browser endpoints. Invalid ROM placeholders need replacing with real sensor addresses.

```mermaid
flowchart TD
    A["Seven DS18B20 OneWire buses"]:::input
    B["DHT22 environmental channels"]:::input
    C["Sensor ROM mapping"]:::data
    D["Sensor acquisition"]:::logic
    E["Value formatting"]:::logic
    F["SD CSV recording"]:::data
    G["Local dashboard"]:::output
    H["Device file / JSON routes"]:::output
    I["Offline preview has no readings"]:::guard
    J["Separate browser preview"]:::output
    A --> D
    B --> D
    C --> D
    D --> E
    E --> F
    E --> G
    F --> H
    I --> J
    classDef input fill:#123E43,stroke:#2DD4BF,color:#E6FFFB,stroke-width:2px
    classDef logic fill:#173C62,stroke:#60A5FA,color:#EFF6FF,stroke-width:2px
    classDef data fill:#553E20,stroke:#F59E0B,color:#FFF7DB,stroke-width:2px
    classDef output fill:#184A36,stroke:#4ADE80,color:#ECFDF5,stroke-width:2px
    classDef guard fill:#334155,stroke:#94A3B8,color:#F1F5F9,stroke-width:2px
```

**Color key:** Teal = input · Blue = processing · Amber = settings/storage · Green = output · Slate = constraints

**Source files**

- [`ESP32_Logger_v3_1_fixed/ESP32_Logger_v3_1_fixed.ino`](ESP32_Logger_v3_1_fixed/ESP32_Logger_v3_1_fixed.ino)

## 02 · What this project demonstrates

- Seven OneWire buses and individually mapped DS18B20 sensor positions.
- DHT22 environmental input and SD-card CSV recording.
- Local display with data and file endpoints in device firmware.
- Published dashboard preview with 40 temperature and nine environmental placeholders; no recorded or fabricated measured values.

## 03 · Scope and hardware requirements

ESP32 temperature/humidity logging prototype: seven OneWire buses, DS18B20 address mapping, DHT22, SD card CSV logging and local AP dashboard. Requires OneWire, DallasTemperature and DHT Arduino libraries. All hardware-specific sensor ROM addresses have been replaced with deliberately invalid placeholders; replace them with the addresses of your own sensors before use. No measured data or logs are included.

## 04 · Build and run
Open "ESP32_Logger_v3_1_fixed/ESP32_Logger_v3_1_fixed.ino" using Arduino IDE with board FQBN "esp32:esp32:esp32". Install the required libraries and select the appropriate hardware board. Change the demonstration SoftAP password before any device use. Firmware hosts a local dashboard; no public cloud service is implied. No physical-device test was performed for this release-preparation copy.

## 05 · Build verification
PASS: Arduino CLI, ESP32 Arduino core 3.3.8, board FQBN esp32:esp32:esp32. Flash 1,011,606 bytes (77%); static RAM 48,580 bytes (14%). No hardware flashing or actual measurements. Sensor ROM placeholders must be configured before use.

## 06 · Browser demonstration

Offline display adapted from actual firmware dashboard CSS and 40 DS18B20 / nine environmental cards. No simulated or recorded readings; CSV and JSON actions disabled. No network or device connection.
