# ADR 0006: No BLE provisioning

Status: accepted (option documented, not implemented)

## Context
Provisioning via `WiFiProv.h` with a QR code and the Espressif app is the most elegant way to get
credentials onto the device.

## Decision
Do not implement it. The ATOM Lite has 4 MB of flash; the BLE stack plus WiFi, MQTT, HTTPS and
OTA (two app partitions) would not leave a comfortable margin. Setup uses a captive portal and
Improv Serial instead.

## Update
The flash argument is no longer hypothetical: the image without BLE is already 1.55 MB and needed
a larger partition table (ADR 0009). What the BLE stack would add has not been measured.

## Revisit when
The flash budget changes (larger flash, or the app shrinks substantially).
