# ADR 0008: ESP-IDF MQTT and HTTP clients instead of Arduino libraries

Status: accepted

## Decision
MQTT uses `esp_mqtt_client` and ntfy uses `esp_http_client`, both shipped with the framework and
maintained by Espressif, instead of PubSubClient / HTTPClient.

## Rationale
- No third-party dependency to pin and audit; only WiFiManager and Improv are external.
- TLS with the built-in certificate bundle and hostname verification is a configuration field,
  not code. `skip_cert_common_name_check` and `setInsecure()` are never used.
- The MQTT client runs in its own task and does not block `loop()`; the Arduino libraries'
  blocking connect would eat into the 5 s watchdog budget.

## Consequences
- Events arrive on another task. The adapter copies them into a queue and `IMqttLink::pump()`
  hands them over on the loop task, so application state stays single-threaded.
- ntfy requests run in a dedicated task; `send()` only enqueues. An alarm push is retried for up
  to 30 minutes, including while WiFi is down.
- Both clients allocate internally. "No heap allocation after boot" therefore holds for our code,
  not for the vendor stacks.
- MQTT TLS verifies against public CAs only. A broker with a self-signed certificate does not
  work until custom CA upload exists. Plain MQTT on a trusted LAN remains the default.
