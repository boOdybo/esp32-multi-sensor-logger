# ESP32 multi-sensor logger

ESP32 temperature/humidity logging prototype: seven OneWire buses, DS18B20 address mapping, DHT22, SD card CSV logging and local AP dashboard. Requires OneWire, DallasTemperature and DHT Arduino libraries. All hardware-specific sensor ROM addresses have been replaced with deliberately invalid placeholders; replace them with the addresses of your own sensors before use. No measured data or logs are included.

## Build and run
Open "ESP32_Logger_v3_1_fixed/ESP32_Logger_v3_1_fixed.ino" using Arduino IDE with board FQBN "esp32:esp32:esp32". Install the required libraries and select the appropriate hardware board. Change the demonstration SoftAP password before any device use. Firmware hosts a local dashboard; no public cloud service is implied. No physical-device test was performed for this release-preparation copy.

## Build verification
PASS: Arduino CLI, ESP32 Arduino core 3.3.8, board FQBN esp32:esp32:esp32. Flash 1,011,606 bytes (77%); static RAM 48,580 bytes (14%). No hardware flashing or actual measurements. Sensor ROM placeholders must be configured before use.

## Browser preview
[Open the live educational browser preview](https://boodybo.github.io/esp32-multi-sensor-logger/). [Preview source](docs/index.html). Offline display adapted from actual firmware dashboard CSS and 40 DS18B20 / nine environmental cards. No simulated or recorded readings; CSV and JSON actions disabled. No network or device connection.
