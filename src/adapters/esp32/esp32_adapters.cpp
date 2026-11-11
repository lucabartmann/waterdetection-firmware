#include "adapters/esp32/esp32_adapters.h"

#include <Arduino.h>
#include <esp_system.h>

#include "adapters/esp32/pins.h"

namespace wd {

namespace {
// Probe is powered 50 ms per cycle. 40 ms leaves the reading time to settle while still ending
// the pulse inside the budget even if one loop iteration runs a few milliseconds long.
constexpr uint32_t kCycleMs = 5000;
constexpr uint32_t kReadAfterMs = 40;
// ESP32 ADC readings are noisy; averaging inside one pulse costs well under a millisecond.
constexpr int kReadsPerSample = 8;

constexpr const char* kNvsNamespace = "wd";
constexpr const char* kKeyWetMv = "wet_mv";
constexpr const char* kKeyTouch = "touch_thr";
}  // namespace

Milliseconds Esp32Clock::now() {
    return Milliseconds{static_cast<uint32_t>(millis())};
}

void Esp32MoistureSensor::begin() {
    pinMode(pins::kSensorPower, OUTPUT);
    digitalWrite(pins::kSensorPower, LOW);
    pinMode(pins::kSensorAdc, INPUT);
    // 11 dB covers roughly 0 to 3.1 V, enough headroom for the 0.30 V default and any
    // recalibration.
    analogSetPinAttenuation(pins::kSensorAdc, ADC_11db);
}

std::optional<Millivolts> Esp32MoistureSensor::poll() {
    const uint32_t now = static_cast<uint32_t>(millis());
    if (!powered_) {
        if (haveCycle_ && now - cycleStartMs_ < kCycleMs) {
            return std::nullopt;
        }
        digitalWrite(pins::kSensorPower, HIGH);
        powered_ = true;
        haveCycle_ = true;
        cycleStartMs_ = now;
        return std::nullopt;
    }
    if (now - cycleStartMs_ < kReadAfterMs) {
        return std::nullopt;
    }
    uint32_t sum = 0;
    for (int i = 0; i < kReadsPerSample; ++i) {
        sum += analogReadMilliVolts(pins::kSensorAdc);
    }
    digitalWrite(pins::kSensorPower, LOW);
    powered_ = false;
    return Millivolts{static_cast<int32_t>(sum / kReadsPerSample)};
}

void Esp32Siren::begin() {
    pinMode(pins::kSiren, OUTPUT);
    digitalWrite(pins::kSiren, LOW);
#ifdef SIREN_TONE_HZ
    ledcAttach(pins::kSiren, SIREN_TONE_HZ, 8);
#endif
}

void Esp32Siren::setOn(bool on) {
#ifdef SIREN_TONE_HZ
    // Passive piezo: needs an AC drive near its resonance to be loud. DC only clicks.
    ledcWriteTone(pins::kSiren, on ? SIREN_TONE_HZ : 0);
#else
    // Active buzzer (has its own oscillator): DC level is enough.
    digitalWrite(pins::kSiren, on ? HIGH : LOW);
#endif
}

void Esp32StatusLed::show(const LedFrame& frame) {
    const auto scale = [&frame](uint8_t channel) {
        return static_cast<uint8_t>(
            (static_cast<uint32_t>(channel) * frame.brightnessPercent + 50) / 100);
    };
    rgbLedWrite(pins::kLed, scale(frame.color.r), scale(frame.color.g), scale(frame.color.b));
}

uint16_t Esp32TouchButton::readRaw() {
    return touchRead(pins::kTouch);
}

void Esp32PushButton::begin() {
    // GPIO39 is input-only and has no internal pullup; the board provides an external one.
    pinMode(pins::kButton, INPUT);
}

bool Esp32PushButton::isPressed() {
    return digitalRead(pins::kButton) == LOW;
}

Settings Esp32SettingsStore::load() {
    Settings settings;
    if (!prefs_.begin(kNvsNamespace, /*readOnly=*/true)) {
        // Nothing stored yet (first boot): defaults are the intended result, not an error.
        return settings;
    }
    settings.wetThreshold =
        Threshold{Millivolts{prefs_.getInt(kKeyWetMv, Threshold::kDefault.value())}};
    const uint16_t touch = prefs_.getUShort(kKeyTouch, kDefaultTouchThreshold);
    settings.touchThreshold = touch == 0 ? kDefaultTouchThreshold : touch;
    prefs_.end();
    return settings;
}

void Esp32SettingsStore::save(const Settings& settings) {
    if (!prefs_.begin(kNvsNamespace, /*readOnly=*/false)) {
        return;
    }
    prefs_.putInt(kKeyWetMv, settings.wetThreshold.wetAtOrAbove().value());
    prefs_.putUShort(kKeyTouch, settings.touchThreshold);
    prefs_.end();
}

void SerialLog::line(const char* text) {
    Serial.println(text);
}

const char* SerialConsole::poll() {
    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (improv_.feed(static_cast<uint8_t>(c), static_cast<uint32_t>(millis()))) {
            continue;
        }
        if (c == '\r' || c == '\n') {
            if (overflow_) {
                // Overlong input is rejected as a whole instead of executing a truncated command.
                overflow_ = false;
                length_ = 0;
                buffer_[0] = '?';
                buffer_[1] = '\0';
                return buffer_;
            }
            if (length_ > 0) {
                buffer_[length_] = '\0';
                length_ = 0;
                return buffer_;
            }
            continue;
        }
        if (length_ < sizeof buffer_ - 1) {
            buffer_[length_++] = static_cast<char>(c);
        } else {
            overflow_ = true;
        }
    }
    return nullptr;
}

const char* resetReasonName() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:
            return "power-on";
        case ESP_RST_EXT:
            return "external pin";
        case ESP_RST_SW:
            return "software reset";
        case ESP_RST_PANIC:
            return "panic";
        case ESP_RST_INT_WDT:
            return "interrupt watchdog";
        case ESP_RST_TASK_WDT:
            return "task watchdog";
        case ESP_RST_WDT:
            return "other watchdog";
        case ESP_RST_DEEPSLEEP:
            return "deep sleep wake";
        case ESP_RST_BROWNOUT:
            return "brownout";
        default:
            return "unknown";
    }
}

}  // namespace wd
