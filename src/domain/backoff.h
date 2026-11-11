#pragma once

#include <cstdint>

#include "domain/units.h"

namespace wd {

// Exponential backoff with jitter. Jitter keeps many devices from reconnecting in lockstep after a
// broker or router outage; the cap keeps the worst-case recovery time bounded.
class Backoff {
public:
    constexpr Backoff(Milliseconds initial, Milliseconds maximum)
        : initial_(initial), maximum_(maximum), current_(initial) {}

    // Returns a delay in [current/2, current], then doubles current up to the cap.
    constexpr Milliseconds nextDelay(uint32_t random) {
        const uint32_t half = current_.value() / 2;
        const uint32_t delay = half + (half == 0 ? 0 : random % (half + 1));
        const uint32_t doubled =
            current_.value() > maximum_.value() / 2 ? maximum_.value() : current_.value() * 2;
        current_ = Milliseconds{doubled};
        return Milliseconds{delay};
    }

    constexpr void reset() { current_ = initial_; }

private:
    Milliseconds initial_;
    Milliseconds maximum_;
    Milliseconds current_;
};

}  // namespace wd
