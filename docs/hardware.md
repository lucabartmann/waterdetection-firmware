# Hardware

Board: M5Stack ATOM Lite (ESP32-PICO-D4, 4 MB flash). PlatformIO board id `m5stack-atom`.
There is no on-chip debugger on this board; use the serial console (115200 baud).

## Pinout (binding)

| Function | GPIO | Notes |
|---|---|---|
| Sensor supply | 26 | Grove yellow. Pulsed: 50 ms every 5 s |
| Sensor input | 32 | Grove white. ADC1_CH4 |
| Touch pad | 33 | T8, copper tape in the lid |
| Piezo + | 23 | Piezo - to GND |
| RGB LED | 27 | SK6812, onboard |
| Button | 39 | Onboard, input-only, external pullup, active low |

Defined in `src/adapters/esp32/pins.h`.

## Circuit constraints

- GPIO32 stays on ADC1. ADC2 cannot be used while WiFi is active.
- A **100 kOhm pulldown from GPIO32 to GND** is part of the circuit. The Arduino/ESP-IDF ADC
  drivers do not enable an internal pulldown on ADC pins; without the resistor the input
  floats and false-alarms.
- The sensor is only powered 50 ms per 5 s. This protects the probe contacts from corrosion;
  it is not a power-saving measure and must not be removed.
- On the classic ESP32 the raw touch value **drops** on contact (it rises on the S3).

## Sensor wiring (unverified)

The Shelly Leak Sensor Cable's 3.5 mm jack does not document which two of its three contacts
carry the signal. The wiring assumes tip (T) and sleeve (S). If the device never detects water,
try the other pair; the wet threshold can be changed over serial without re-flashing.

## Open hardware questions

- **Piezo type.** The specification says "digital out". An *active* buzzer (built-in oscillator)
  works with a DC level, which is the default. A *passive* piezo disc needs an AC drive and only
  clicks on DC. Build with `-DSIREN_TONE_HZ=2700` for a passive piezo (the build with that flag
  compiles; it has not been heard on real hardware).

## Calibration

Both thresholds depend on the real lid and sensor and **must be measured on the device**.
Defaults (wet 300 mV, touch 30) are placeholders.

1. Connect via USB and open the console: `pio device monitor`.
2. `cal on` streams raw values: `CAL touch=<raw> threshold=<n>` every 250 ms and
   `CAL sensor=<mV> threshold=<mV>` once per 5 s sensor pulse.
3. **Touch:** note the raw value untouched, then while touching the lid. Pick a threshold
   between them (touched means `raw < threshold`) and set it with `touch <raw>`.
4. **Wet:** note the sensor reading with a dry cable, then with the cable in a little water.
   Set `wet <mV>` between the two, closer to the dry value for sensitivity. A 50 mV hysteresis
   applies below the threshold.
5. `cal off` stops the stream. Thresholds are stored in NVS and survive resets.

Other console commands: `help`, `status`, `arm`, `disarm`, `mute`, `unmute`, `ack`, `test`.
`armed` and `siren_muted` are not persisted (ADR 0005).
