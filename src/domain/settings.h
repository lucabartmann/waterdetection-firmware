#pragma once

#include <cstdint>

#include "domain/threshold.h"

namespace wd {

// Placeholder until calibrated on hardware: on the classic ESP32 the raw value DROPS on touch.
// TODO(calibration): measure idle vs. touched raw values on the real lid and adjust.
inline constexpr uint16_t kDefaultTouchThreshold = 30;

struct Settings {
    Threshold wetThreshold{};
    uint16_t touchThreshold{kDefaultTouchThreshold};
    bool armed{true};  // Safe default: armed.
    // siren_muted is deliberately absent: it must not survive a reset.
};

}  // namespace wd
