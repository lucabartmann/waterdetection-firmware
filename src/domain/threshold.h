#pragma once

#include "domain/units.h"

namespace wd {

// Highest voltage the ADC path can physically report (3.3 V rail). Anything outside
// [0, kMaxPlausible] is a measurement fault, not "very wet".
inline constexpr Millivolts kMaxPlausible{3300};

constexpr bool isPlausible(Millivolts sample) {
    return sample >= Millivolts{0} && sample <= kMaxPlausible;
}

class Threshold {
public:
    // Below kMin the hysteresis band would reach zero volts and a wet state could never clear.
    static constexpr Millivolts kMin{100};
    static constexpr Millivolts kMax{3000};
    // Hysteresis stops a reading hovering around the threshold from flapping wet/dry.
    static constexpr Millivolts kHysteresis{50};
    static constexpr Millivolts kDefault{300};

    constexpr Threshold() = default;
    // Clamps instead of rejecting: a corrupt NVS value must never disable detection.
    constexpr explicit Threshold(Millivolts wetAtOrAbove) : wetAtOrAbove_(clamp(wetAtOrAbove)) {}

    constexpr Millivolts wetAtOrAbove() const { return wetAtOrAbove_; }
    constexpr Millivolts dryBelow() const {
        return Millivolts{wetAtOrAbove_.value() - kHysteresis.value()};
    }

    // Inside the hysteresis band the previous classification is kept.
    constexpr bool isWet(Millivolts sample, bool wasWet) const {
        return wasWet ? sample >= dryBelow() : sample >= wetAtOrAbove_;
    }

    friend constexpr bool operator==(Threshold a, Threshold b) {
        return a.wetAtOrAbove_ == b.wetAtOrAbove_;
    }

private:
    static constexpr Millivolts clamp(Millivolts v) {
        return v < kMin ? kMin : (v > kMax ? kMax : v);
    }

    Millivolts wetAtOrAbove_{kDefault};
};

}  // namespace wd
