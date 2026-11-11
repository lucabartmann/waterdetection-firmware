#include "domain/touch_gesture.h"

namespace wd {

Gesture TouchGestureDetector::update(bool touched, Milliseconds now) {
    if (touched) {
        if (!pressedAt_) {
            pressedAt_ = now;
        }
        return Gesture::None;
    }
    if (!pressedAt_) {
        return Gesture::None;
    }
    const Milliseconds held = elapsed(now, *pressedAt_);
    pressedAt_.reset();
    if (held >= kAckMin && held <= kAckMax) {
        return Gesture::Acknowledge;
    }
    if (held >= kTestMin && held <= kTestMax) {
        return Gesture::TestAlarm;
    }
    return Gesture::None;
}

}  // namespace wd
