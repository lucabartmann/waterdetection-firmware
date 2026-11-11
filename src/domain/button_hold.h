#pragma once

#include <optional>

#include "domain/units.h"

namespace wd {

// Fires exactly once per press when the button has been held for kHoldTime. Used for the
// configuration reset: long enough that it cannot happen by accident.
class ButtonHoldDetector {
public:
    static constexpr Milliseconds kHoldTime{10000};

    bool update(bool pressed, Milliseconds now) {
        if (!pressed) {
            pressedAt_.reset();
            fired_ = false;
            return false;
        }
        if (!pressedAt_) {
            pressedAt_ = now;
        }
        if (!fired_ && elapsed(now, *pressedAt_) >= kHoldTime) {
            fired_ = true;
            return true;
        }
        return false;
    }

private:
    std::optional<Milliseconds> pressedAt_;
    bool fired_{false};
};

}  // namespace wd
