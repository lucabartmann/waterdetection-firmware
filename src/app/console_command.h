#pragma once

#include <cstdint>

namespace wd {

enum class CommandKind : uint8_t {
    Empty,
    Unknown,
    Help,
    Status,
    CalibrationOn,
    CalibrationOff,
    SetWetThreshold,
    SetTouchThreshold,
    Arm,
    Disarm,
    Mute,
    Unmute,
    Acknowledge,
    TestAlarm
};

struct Command {
    CommandKind kind{CommandKind::Empty};
    int32_t value{0};
};

// Pure parser for the serial console, kept free of Arduino types so it is testable on the host.
Command parseCommand(const char* line);

}  // namespace wd
