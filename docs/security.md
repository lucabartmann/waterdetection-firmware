# Security model

Status: **implemented and unit-tested, not yet verified on hardware.** Each measure below names
where it lives. The hardware checks are in `docs/hardware-test-plan.md`, section 10 (plus 7, 8 and 9).

## What is being protected

| Asset | Why it matters |
|---|---|
| Alarm integrity | A forged "disarm" or a dead device means an undetected leak. This is the main safety goal. |
| WLAN / MQTT credentials | Stored on the device, reachable through its network position. |
| ntfy topic | On `ntfy.sh` the topic name is the only secret: whoever knows it can read and forge alerts. |
| Firmware integrity | OTA is a remote code path onto a device inside the home network. |

## Threat model

In scope: other devices on the same LAN, a malicious or compromised IoT device on the guest/IoT
network, passive sniffing on the LAN, someone near the house during setup, a supply-chain
problem in a dependency or release artifact.

Out of scope: an attacker with physical access and time (see "Accepted risks"), a compromised
Home Assistant or broker, nation-state adversaries.

## Measures

### Setup and provisioning (`connectivity.cpp`, `improv_serial.cpp`, ADR 0007)
- Setup hotspot is WPA2 with a per-device random password, never open. It is only up for a
  limited window (10 min) after first boot without config or after the 10 s button reset.
  The exact choice is recorded in an ADR in step 5.
- The portal is plain HTTP on a closed, WPA2-protected, short-lived AP. It stops after 10 minutes
  and no web server runs in normal operation.
- Values echoed back into the portal page cannot contain HTML-significant characters; the MQTT
  password is never echoed. Leaving it empty keeps the stored one.
- All provisioning input is length- and charset-validated before it is written to NVS.
- Improv Serial works only over the USB cable (physical access required).
- Credentials are never logged; the console masks them in every status output.
- The reset gesture (button held 10 s) is acknowledged visibly on the LED.

### Network (`esp32_mqtt_link.cpp`, `esp32_push_sender.cpp`, `ha_bridge.cpp`)
- MQTT: authentication required (documented broker setup). TLS on 8883 supported with
  certificate verification against a provided CA; plain 1883 remains allowed on a trusted LAN
  and the portal warns about it.
- MQTT commands (`armed`, `siren_muted`, test, acknowledge) are only honoured on the
  authenticated session. Recommended broker ACL: only Home Assistant may publish to `/set` topics.
- Audit trail: disarming, muting, and every reboot (with `esp_reset_reason()`) are announced via
  ntfy and MQTT, so a silent disarm or a crash loop is visible.
- ntfy: HTTPS with certificate verification, never `setInsecure()`. The device generates the
  topic from the hardware RNG (>= 128 bit) during provisioning instead of letting a human pick
  `waterleak`. Bearer-token auth is supported for self-hosted servers.
- OTA: per-device random password generated at provisioning. A new image must run for 60 seconds
  before it is confirmed; if it resets earlier, the bootloader rolls back. Confirmation is not
  tied to network state, so a router outage during an update cannot discard a good image.
- Reconnect with exponential backoff and jitter, so a broker outage does not become a
  reconnect storm.
- No unused services (no telnet, no mDNS beyond what OTA needs, no default web server).

### Reliability as security
- Task watchdog is on; a hung main loop resets the device.
- Boots armed and unmuted after every reset (ADR 0005).
- Local siren and LED never depend on network state.
- Sensor fault is detected (no valid reading for 30 s) and reported instead of staying silent.
- Implausible ADC values can neither raise nor clear an alarm.

### Supply chain (`.github/`, `scripts/build-site.sh`)
- Platform and library versions are pinned exactly in `platformio.ini`.
- CI uses least-privilege `permissions`, pins third-party actions, and Dependabot watches them.
- The web installer only serves binaries built by CI from a tagged commit, with checksums
  published next to them.
- No credentials exist in the repository, in CI, or in build artifacts (ADR 0004 / `build_config.h`).

## Deliberately not done

- **Flash encryption and Secure Boot.** They burn irreversible eFuses, block casual re-flashing
  and complicate OTA. For a home gift device that is more risk than benefit. Consequence: someone
  with USB access can read NVS (credentials). See accepted risks.
- **BLE provisioning** (ADR 0006).

## Open decisions

- Auto re-arm: should `disarm` expire by itself after a set time? Safer, but not in the
  specification. Proposed, not built.
- Improv Serial accepts WiFi credentials from anyone with a USB connection and does not ask for
  a button press first (Improv offers an authorization state for that). Physical access already
  allows the button reset, so this was left simple.
- Custom CA upload for MQTT TLS, so a self-signed broker can be verified (ADR 0008).
- Whether MQTT TLS should become the default once the setup flow can handle a CA upload.

## Accepted risks

- Physical access exposes WLAN, MQTT and ntfy credentials. Mitigation for the recipient: put the
  device on a guest or IoT WLAN with its own password, not the main one.
- Plain-text MQTT on a trusted LAN can be sniffed by anyone on that LAN.
- Secrets in NVS are not encrypted. The hotspot password, OTA password and ntfy topic can be read
  from the serial console (`secrets`) by anyone with USB access.
- `esp_random()` is only true randomness once the radio runs; the firmware starts WiFi before
  generating secrets for that reason (see `main.cpp`).
- The vendor stacks (esp-mqtt, esp_http_client, WiFiManager) allocate internally, so "no heap
  after boot" holds for this project's code only.
- Anyone at the device can acknowledge the siren or wipe its config with the button.
- ntfy delivers nothing when the device itself is dead. Only Home Assistant (via the MQTT last
  will) notices that. A heartbeat is conceivable but not specified.
