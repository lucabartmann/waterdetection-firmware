# Hardware test plan

Everything in this repository was built and unit-tested on a Mac. **None of it has run on a real
ATOM Lite yet.** This plan is the order in which to find out what still needs fixing, cheapest and
safest checks first. Work through it top to bottom; later sections assume the earlier ones pass.

Tick the boxes, and write down what you saw wherever the result differs from "Expect".

## What is still an assumption

These are the places where the code encodes a guess. Each has a test below that settles it.

| # | Assumption | Settled in |
|---|---|---|
| A1 | Grove yellow wire is GPIO26 (supply), white is GPIO32 (input) | 3.3 |
| A2 | The Shelly cable's tip and sleeve carry the wet/dry signal | 3.3 |
| A3 | Wet reading is higher than dry (probe is a resistance from supply to input) | 3.3 |
| A4 | The piezo is an *active* buzzer (DC is enough) | 4.1 |
| A5 | Touch raw value drops well below the default 30 on contact | 3.1 |
| A6 | `rgbLedWrite` color order matches the SK6812 (white looks white, red looks red) | 2.2 |
| A7 | The 100 kOhm pulldown is fitted, so a bare input reads near 0 mV | 3.2 |
| A8 | The task watchdog really resets a hung loop | 8.3 |
| A9 | OTA rollback really restores the old image after a crash | 9.3 |

## 0. Preparation

- [ ] Tools: USB cable that carries data (not charge-only), `pio` on the Mac, a multimeter,
      a resistor of roughly 220 kOhm (any 100 kOhm to 1 MOhm works), two jumper wires.
- [ ] Plug the ATOM Lite in and run `ls /dev/cu.*`. Expect a new `/dev/cu.usbserial-*` or
      `/dev/cu.wchusbserial*`. **Nothing new?** Try another cable first; only then install the
      CH34x (CH9102) or Silicon Labs CP210x driver for your board revision.
- [ ] Before flashing anything else, run `pio test -e native` once more: 101 tests pass.

Open two terminals: one for flashing, one for `pio device monitor` (115200 baud). Leave the
monitor open for the whole session; almost every check below is a line you read there.

## 1. First flash and boot

### 1.1 Flash over USB
```sh
pio run -e atom -t upload
pio device monitor
```
- [ ] Upload finishes. If it can't connect, hold the button while plugging in, or try a lower
      speed: `pio run -e atom -t upload --upload-port /dev/cu.xxx`.

### 1.2 Boot log
Expect, in order (values differ):
```
boot: firmware 0.1.0-dev, reset reason = power-on
first boot: generated device secrets (re-print any time with 'secrets')
setup hotspot : Wasseralarm Setup / password xxxxxxxxxx
ota password  : xxxxxxxxxxxxxxxx
ntfy topic    : xxxxxxxxxxxxxxxxxxxxxxxxxx
audit: booted power-on
wifi: connecting to the stored network
setup: hotspot "Wasseralarm Setup" open for 10 min, WPA2 password: xxxxxxxxxx
ready, type 'help' for console commands
```
- [ ] Lines match. The first-boot block appears **only once**; press the reset pin/replug and
      confirm it does not appear again.
- [ ] **Write the hotspot password on a label** for this device (`secrets` prints it again).
- [ ] Second boot says `reset reason = power-on` or `external pin`; anything with `panic` or
      `watchdog` is a bug: copy the full log.

## 2. Console, LED, button

### 2.1 Console
Type each command; expect a reply within a moment.
- [ ] `help` lists commands.
- [ ] `status` prints `state=dry armed=1 muted=0 sensorFault=0 wetThreshold=300mV touchThreshold=30 lastSensor=...mV touchRaw=...`.
- [ ] `nonsense` prints `unknown command, try 'help'`.
- [ ] `secrets` reprints the three secret lines.

### 2.2 LED (settles A6)
- [ ] At rest the LED is **dim white** (6 %). Tinted pink/green/blue means the color order is
      wrong: report which colors swapped.
- [ ] `disarm` turns it dim orange and logs `audit: DISARMED`; `arm` returns it to white.
- [ ] `test` (testAlarm): LED blinks blue 400 ms on / 600 ms off for 5 s, then back to white;
      log shows `testAlarm started` then `testAlarm ended`.

### 2.3 Onboard button
- [ ] Press briefly during a `test`: it ends early (`testAlarm ended`).
- [ ] Hold for 10 s: LED turns solid purple at 10 s, the log shows `audit: CONFIG RESET button held 10 s`,
      and the device restarts about 1.5 s later. After the restart the *first-boot block appears
      again with a new hotspot password* (config was wiped). Re-label the device.

## 3. Calibration

### 3.1 Touch pad (settles A5)
```
cal on
```
Expect `CAL touch=<n> threshold=30` four times per second.
- [ ] Untouched value: ______   Touching the lid copper tape firmly: ______
- [ ] Touched is clearly **lower**. If the two values are close, the tape isn't connected to
      GPIO33 or is too small.
- [ ] Pick a threshold between them, nearer the untouched side, e.g. `touch 45`.
- [ ] Check the gestures at rest (not calibrating): a 0.3 s touch while an alarm is active
      acknowledges; a 4 s touch starts a testAlarm; a 2 s touch does nothing.

### 3.2 Sensor input, nothing attached (settles A7)
Every 5 s you should see `CAL sensor=<n>mV threshold=300mV plausible=1`.
- [ ] With **no probe connected**, the reading is stable and below ~50 mV. A floating, jumpy
      or high value means the 100 kOhm pulldown from GPIO32 to GND is missing.

### 3.3 Sensor simulation without water (settles A1, A3)
Model: the probe behaves like a resistance from the supply pin to the input, so wet means the
supply voltage leaks into the input through a resistor. With the 100 kOhm pulldown,
`V = 3.3 V * 100k / (100k + R)`: 220 kOhm gives about 1.0 V, 1 MOhm about 0.3 V.
- [ ] Bridge GPIO26 to GPIO32 with the 220 kOhm resistor. Expect readings around 1000 mV.
- [ ] **Nothing changes?** The Grove wires may be the other way round on your cable. Swap the
      resistor to the other two pins and retry. Report which Grove color is which.
- [ ] Remove the resistor: back to ~0 mV.

### 3.4 Real probe (settles A2)
- [ ] Connect the Shelly cable. Dry reading: ______ mV. Put the cable end in a little water: ______ mV.
- [ ] No change? The jack's tip/sleeve assumption (A2) may be wrong; try the ring contact.
- [ ] Set the wet threshold between the two, nearer dry: `wet 400`. Expect
      `wetThreshold=400mV (clamped to 100..3000)`.
- [ ] `cal off`.

## 4. Alarm cycle (resistor or water)

### 4.1 Siren (settles A4)
- [ ] `test`: the siren sounds in short bursts for 5 s. **Only a click?** Your piezo is passive.
      Rebuild with `PLATFORMIO_BUILD_FLAGS="-DSIREN_TONE_HZ=2700" pio run -e atom -t upload`.
- [ ] `mute`, then `test`: the LED blinks, the siren stays silent. `unmute` restores it.

### 4.2 Timing
Use the resistor bridge (3.3) as "wet". Note times from the log.
- [ ] Wet for less than 10 s, then removed: **no** alarm.
- [ ] Wet for 10 s: `alarm raised` after about 10 s, LED blinks red, siren on 400 ms / 600 ms.
- [ ] `ack` (or a short touch, or a short button press): `alarm acknowledged`, siren silent,
      LED solid red (30 %). Water still present: it stays acknowledged.
- [ ] Remove the bridge: `alarm cleared` after about 30 s; LED back to white.
- [ ] Bridge briefly during the 30 s dry phase: the clear timer restarts.
- [ ] `disarm` during an alarm: alarm clears immediately, `audit: DISARMED`.
- [ ] `status` shows `state=alarm`, `acknowledged`, `disarmed` as appropriate along the way.

## 5. Persistence and reset behaviour
- [ ] `wet 450`, replug power: `status` still shows `wetThreshold=450mV`.
- [ ] `touch 45`, replug: still `touchThreshold=45`.
- [ ] `disarm` and `mute`, replug: after boot `status` shows `armed=1 muted=0` again
      (ADR 0005: both deliberately reset).

## 6. WiFi setup, three ways

Start each from a wiped device (hold the button 10 s) unless noted.

### 6.1 Browser (Improv Serial)
Needs Chrome or Edge on a desktop. Until the repository is published and tagged, test locally:
```sh
pio run -e atom-release
scripts/build-site.sh 0.0.0-local
python3 -m http.server --directory site 8000
```
Open `http://localhost:8000` (localhost counts as secure for Web Serial).
- [ ] The page shows the version and the Install button; "unsupported" is hidden.
- [ ] Install, pick the port, let it flash, then choose **Connect to Wi-Fi** and select your network.
- [ ] Monitor shows `improv: connecting to the submitted network` then `improv: connected, credentials stored`
      and `wifi: online, ip ...`.
- [ ] Wrong password: dialog reports it can't connect; monitor shows `improv: could not connect`.
- [ ] Console still works afterwards (`status`), i.e. Improv and text share the port.

### 6.2 Captive portal
- [ ] On a wiped device the monitor shows the hotspot line right after boot.
- [ ] A phone sees the network `Wasseralarm Setup`, asks for the label password, and opens the
      portal automatically (or browse to `192.168.4.1`).
- [ ] The page has the network list, WiFi password and the MQTT / ntfy / OTA fields on **one page**.
      The ntfy topic and OTA password are prefilled with generated values; the MQTT password
      field is empty.
- [ ] Submit: monitor shows `setup: saved, restarting once the network is up`, then the device
      restarts and logs `wifi: online`.
- [ ] Invalid input (e.g. ntfy server `http://x`): monitor shows `setup: rejected, ...` and the old
      config stays. (The portal page itself says "saved"; that's a known limitation.)
- [ ] Leave the hotspot untouched for 10 minutes: `setup: hotspot closed, retrying the stored network`,
      and the SSID disappears.

### 6.3 Reset gesture
- [ ] Covered by 2.3; also confirm the stored WiFi network is forgotten (device opens the hotspot).

## 7. MQTT and Home Assistant

You need a broker. On the Mac:
```sh
brew install mosquitto
printf 'listener 1883\nallow_anonymous true\n' > /tmp/wd-mosquitto.conf
mosquitto -c /tmp/wd-mosquitto.conf
mosquitto_sub -v -t 'waterdetection/#' -t 'homeassistant/#'   # in another terminal
```
Enter the Mac's LAN IP as MQTT host in the portal (6.2) and leave user/password empty.
- [ ] After connect the subscriber shows retained messages: nine
      `homeassistant/<component>/wd-xxxxxx/<object>/config` payloads, `waterdetection/wd-xxxxxx/availability`
      = `online`, and `waterdetection/wd-xxxxxx/state` with a JSON body.
- [ ] State JSON updates when the sensor reading changes (every 5 s) and on every state change.
- [ ] Commands work:
      `mosquitto_pub -t waterdetection/wd-xxxxxx/armed/set -m OFF` disarms (log: `audit: DISARMED`);
      `-m ON` re-arms. `.../siren_muted/set` ON/OFF, `.../acknowledge/set` PRESS,
      `.../test_alarm/set` PRESS, `.../wet_threshold/set` `450.0`.
- [ ] Garbage (`-m maybe`) changes nothing.
- [ ] Kill the device's power: after roughly 45 s the broker publishes `offline` on the
      availability topic (last will, keepalive 30 s).
- [ ] Stop the broker for two minutes, then restart it: the device reconnects on its own,
      republishes discovery and state, with growing pauses between attempts (not a tight loop).

With Home Assistant (MQTT integration pointing at the same broker):
- [ ] A device **Water alarm** appears with: Water (moisture), Alarm, Sensor fault, Armed, Siren
      muted, Acknowledge, Test alarm, Wet threshold, Sensor voltage.
- [ ] The switches and buttons work and the states follow reality.
- [ ] Unplugging the device turns all entities `unavailable` after about a minute.

Authentication (optional but recommended): create a mosquitto password file, set
`allow_anonymous false`, enter user and password in the portal.
- [ ] Connection works with the right password and is refused with a wrong one (monitor stays quiet,
      subscriber sees no `online`).

## 8. ntfy push, watchdog

### 8.1 Push
Install the ntfy app (or open `https://ntfy.sh/<topic>`), subscribe to the topic from `secrets`.
- [ ] Boot produces a low-priority "Water alarm device restarted (reset reason: ...)" message.
- [ ] `disarm` produces a high-priority "Water alarm DISARMED"; `arm` a low one.
- [ ] A real alarm (3.3 bridge for 10 s) produces an urgent "Water alarm"; clearing produces
      "Water alarm cleared".
- [ ] Acknowledging or testing sends **nothing** (your own actions).
- [ ] Unplug the router, trigger an alarm, plug the router back in within 30 minutes: the push
      arrives late but arrives.
- [ ] In the portal clear the ntfy topic, restart: no more pushes, and the topic is **not**
      regenerated on the next boot.

### 8.2 Offline behaviour
- [ ] With WiFi off, an alarm still blinks the LED and sounds the siren (local logic is independent).
- [ ] Monitor shows `wifi: connection lost`, then reconnect attempts with growing intervals,
      then `wifi: online` when the router returns.

### 8.3 Watchdog (settles A8)
There is deliberately no console command to hang the device. Use a scratch edit:
add `while (true) {}` as the first line of `loop()` in `src/main.cpp`, flash, and do **not** commit it.
- [ ] After about 5 s the device resets; the next boot logs `reset reason = task watchdog`.
- [ ] Revert the edit and reflash.

## 9. OTA

### 9.1 Update over WiFi
Any build will do; this only proves the path works. Use the OTA password from `secrets` and the device's
hostname (`wd-xxxxxx.local`) or IP:
```sh
PLATFORMIO_UPLOAD_FLAGS="--auth=<ota password>" pio run -e atom-ota -t upload --upload-port wd-xxxxxx.local
```
- [ ] Monitor: `ota: update starting`, `ota: update finished, rebooting`, then a normal boot.
- [ ] About a minute later: `ota: running image confirmed`.

### 9.2 Wrong password
- [ ] Same command with a wrong `--auth` fails with an authentication error and the device keeps running.

### 9.3 Rollback (settles A9)
Make a scratch build that crashes: add `ESP.restart();` as the first line of `setup()`, upload it
over OTA, and **do not commit it**.
- [ ] The device reboots once, then comes back running the *previous* firmware (check the version in
      the boot line or by `status` working again). It must not boot-loop on the bad image.
- [ ] Revert the edit.

## 10. Security spot checks
- [ ] After setup, the SSID `Wasseralarm Setup` is gone from a phone's WiFi list (once the 10 minutes passed
      or the device is online).
- [ ] A device that lost its WiFi at boot shows the hotspot only with WPA2 (never an open network).
- [ ] Open the portal and view page source: no MQTT password, no WiFi password in the HTML.
- [ ] Before pushing anything, search the repository for your real secrets: `grep -rIF -e '<wifi password>' -e '<mqtt password>' -e '<ntfy topic>' --exclude-dir=.pio --exclude-dir=.git .` finds nothing.
- [ ] Optional: MQTT over TLS against a broker with a publicly trusted certificate: set port 8883
      and TLS `y` in the portal; it connects. A broker with a self-signed certificate must **fail**
      (known limitation, ADR 0008).

## 11. Long run
- [ ] Leave it powered for 24 hours with the probe dry. Expect no restarts (`reset reason`
      still only your last manual reset), no false alarm, and `status` still plausible.
- [ ] Pull power for 10 seconds and restore: it boots armed, reconnects, and publishes `audit: booted` + the ntfy
      "restarted" message.

## Results

| Section | Result | Notes |
|---|---|---|
| 1 Flash and boot | | |
| 2 Console, LED, button | | |
| 3 Calibration | | |
| 4 Alarm cycle | | |
| 5 Persistence | | |
| 6 WiFi setup | | |
| 7 MQTT / HA | | |
| 8 ntfy, watchdog | | |
| 9 OTA | | |
| 10 Security | | |
| 11 Long run | | |

Anything that failed: copy the monitor output around the failure, the section number, and what
you did. That is enough to fix it without a debugger.
