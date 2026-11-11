# Wasseralarm / waterdetection-firmware

Firmware for a small water-leak alarm built on an **M5Stack ATOM Lite** (ESP32) and a Shelly
leak-sensor cable. It sounds a siren and blinks red when water reaches the cable, pushes a
notification to your phone, and integrates with Home Assistant.

> **Status:** the firmware builds, 101 unit tests pass on the host, and CI is configured. It has
> **not yet run on real hardware.** Follow [`docs/hardware-test-plan.md`](docs/hardware-test-plan.md)
> for the first bring-up; expect to calibrate two thresholds.

<!-- TODO: photo of the finished device -->
<!-- TODO: wiring diagram -->

## What it does

- Detects water, debounced: alarm after **10 s** continuously wet, all-clear after **30 s** dry.
- Siren 400 ms on / 600 ms off, LED blinks red in the same rhythm. Works without any network.
- Acknowledge with a short touch on the lid (0.08 to 1.5 s) or the front button.
  A **3 to 10 s touch** runs a 5 s test alarm.
- **Home Assistant** via MQTT auto-discovery, with availability (last will).
- **ntfy** push over HTTPS, independent of Home Assistant.
- **Over-the-air updates**, WiFi/MQTT reconnect with backoff, task watchdog, reset reason logged.
- Boots **armed** every time.

LED: white (dim) = idle · red blinking = alarm · solid red = acknowledged · blue blinking = test ·
yellow = sensor fault · dim orange = disarmed · solid purple = configuration being erased.

## Hardware

| Part | Pin |
|---|---|
| Sensor supply (pulsed 50 ms every 5 s, protects the probe from corrosion) | GPIO26 |
| Sensor input, ADC1 | GPIO32, with a 100 kOhm pulldown to GND |
| Touch pad (copper tape in the lid) | GPIO33 |
| Piezo | GPIO23 |
| RGB LED / button | GPIO27 / GPIO39 (onboard) |

Details, circuit constraints and the calibration procedure: [`docs/hardware.md`](docs/hardware.md).

## Install

### Easiest: from the browser
Open the installer page (Chrome or Edge on a desktop, USB cable attached):
`https://lucabartmann.github.io/waterdetection-firmware/` *(live once the first release is tagged)*.
Click **Install**, then **Connect to Wi-Fi** when flashing finishes.

### From source
```sh
brew install platformio              # see docs/onboarding-macos.md for everything else
pio run -e atom -t upload            # flash over USB
pio device monitor                   # 115200 baud
```

## Set up

1. **WiFi.** Via the browser installer (above), or hold the front button for 10 seconds, join the
   WiFi network `Wasseralarm Setup` (password: the label on the device, or the `secrets` serial
   command) and use the portal that opens.
2. **Optional in the portal:** MQTT host/port/user/password (empty host switches MQTT off) and the
   ntfy server and topic (empty topic switches ntfy off). The ntfy topic is pre-filled with a
   random value; it is the only secret protecting your alerts on `ntfy.sh`, so keep it random.
3. **Phone:** subscribe to that topic in the ntfy app.
4. **Home Assistant:** add the MQTT integration; the device appears by itself.

## Calibrate (required once)

Both thresholds depend on your lid and your cable. In the serial monitor:
```
cal on          # stream raw readings
touch 45        # touch threshold: between untouched and touched values (touched = lower)
wet 400         # wet threshold in mV: between dry and wet readings
cal off
```
Step by step in [`docs/hardware.md`](docs/hardware.md#calibration).

## Everyday use

- **Alarm sounding:** touch the lid briefly or press the button to silence it. It stays
  acknowledged until the cable has been dry for 30 s.
- **`disarm` / `mute`** (MQTT or serial) last until the next reset. Disarming sends a push.
- **Reset to setup mode:** hold the button for 10 s. The LED turns purple, WiFi and all settings
  are erased, and the setup hotspot opens.
- **Update:** `PLATFORMIO_UPLOAD_FLAGS="--auth=<ota password>" pio run -e atom-ota -t upload --upload-port wd-xxxxxx.local`.
  A new image is only kept if it runs for a minute; otherwise the previous one is restored.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| No `/dev/cu.*` port appears | Charge-only cable, or missing CH9102 / CP210x driver |
| False alarms, jumpy readings | 100 kOhm pulldown on GPIO32 missing |
| Never detects water | Wrong cable contacts (tip/sleeve), or Grove wires swapped; use the resistor test in the test plan |
| Siren only clicks | Passive piezo: build with `-DSIREN_TONE_HZ=2700` |
| LED colors look wrong | Color order mismatch, report it |
| Hotspot appears after a power cut | Router booted slower than the device; it closes after 10 minutes |
| MQTT never connects with TLS | Broker certificate isn't from a public CA (known limitation) |
| Browser installer shows "unsupported" | Use Chrome or Edge on a desktop; Web Serial isn't in Firefox/Safari |

## Development

```sh
pio test -e native          # 101 tests, no hardware, about a second
pio run -e atom             # firmware build
```
Hexagonal architecture: a hardware-free domain (`src/domain`), application logic (`src/app`), ports
(`src/ports`) and ESP32 adapters (`src/adapters/esp32`); `src/main.cpp` only wires them. Test fakes
are in `test/fakes`. CI runs formatting, clang-tidy, the native tests and both firmware builds.

| Document | Content |
|---|---|
| [`docs/hardware-test-plan.md`](docs/hardware-test-plan.md) | First bring-up on a real device |
| [`docs/hardware.md`](docs/hardware.md) | Pinout, circuit, calibration |
| [`docs/security.md`](docs/security.md) | Threat model, measures, accepted risks |
| [`docs/onboarding-macos.md`](docs/onboarding-macos.md) | Toolchain setup, CLion |
| [`docs/cpp-for-java-devs.md`](docs/cpp-for-java-devs.md) | C++ crash course for Java/Go/PHP developers |
| [`docs/adr/`](docs/adr) | Architecture decisions |

Releases: push a tag `vX.Y.Z`; the release workflow builds, publishes the binary with checksums and
deploys the installer page.

## License

MIT, see [`LICENSE`](LICENSE). This is hobby firmware for a safety-adjacent device: it comes with no warranty, and a leak alarm should never be your only protection.
