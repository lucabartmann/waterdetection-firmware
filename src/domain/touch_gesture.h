#pragma once

#include <cstdint>
#include <optional>

#include "domain/units.h"

namespace wd {

enum class Gesture : uint8_t { None, Acknowledge, TestAlarm };

// Classic ESP32: touching LOWERS the raw reading (the S3 does the opposite).
constexpr bool isTouched(uint16_t raw, uint16_t threshold) {
    return raw < threshold;
}

// Classifies by press duration, decided on release. Deciding on release keeps the logic a pure
// function of the input stream; durations in between the two windows are deliberately ignored
// so that a hesitant press never triggers anything.
class TouchGestureDetector {
public:
    static constexpr Milliseconds kAckMin{80};  // Rejects capacitive noise spikes.
    static constexpr Milliseconds kAckMax{1500};
    static constexpr Milliseconds kTestMin{3000};
    static constexpr Milliseconds kTestMax{10000};

    Gesture update(bool touched, Milliseconds now);

private:
    std::optional<Milliseconds> pressedAt_;
};

}  // namespace wd
