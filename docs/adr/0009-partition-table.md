# ADR 0009: Larger OTA partitions

Status: accepted

## Context
With WiFi portal, MQTT, HTTPS with the full certificate bundle and OTA, the image is 1.55 MB
(measured with `pio run -e atom`). The default partition table gives each of the two OTA slots
1.31 MB, so the build failed with "program size greater than maximum allowed".

## Decision
`board_build.partitions = min_spiffs.csv` (shipped with the framework): two 1.97 MB OTA slots,
20 KB NVS, 64 KB core dump, 128 KB unused filesystem. The image uses 79 % of a slot.

## Consequences
- About 420 KB of headroom for features. Re-measure before adding large dependencies.
- The unused filesystem partition shrinks to a token size; nothing in the firmware needs one.
- A device flashed with the default table cannot be OTA-updated into this layout; the first
  flash of a layout change must go over USB (the web installer does this).
- Measuring the BLE provisioning stack (ADR 0006) against this headroom is still open.
