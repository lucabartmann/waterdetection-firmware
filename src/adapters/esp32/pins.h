#pragma once

#include <cstdint>

// Binding hardware specification for the M5Stack ATOM Lite. Do not re-derive or "optimise".
namespace wd::pins {

// Gelbe Grove-Ader. Driven only in short pulses: this is corrosion protection for the probe,
// not power saving. Removing the pulsing would electrolytically eat the sensor contacts.
inline constexpr uint8_t kSensorPower = 26;

// Weisse Grove-Ader. MUST stay on ADC1 (GPIO32-39): ADC2 is unusable while WiFi is active.
// An external 100 kOhm pulldown to GND is part of the circuit; the Arduino/ESP-IDF drivers do
// not enable an internal pulldown on ADC pins, so without it the input floats and false-alarms.
inline constexpr uint8_t kSensorAdc = 32;  // ADC1_CH4

inline constexpr uint8_t kTouch = 33;   // T8, copper tape in the lid
inline constexpr uint8_t kSiren = 23;   // Piezo +, piezo - to GND
inline constexpr uint8_t kLed = 27;     // SK6812, single onboard LED
inline constexpr uint8_t kButton = 39;  // Onboard, input-only, external pullup, active low

}  // namespace wd::pins
