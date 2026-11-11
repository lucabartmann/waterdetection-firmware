#include "app/console_command.h"

#include <cstdlib>
#include <cstring>

namespace wd {

namespace {

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

const char* skipSpaces(const char* p) {
    while (isSpace(*p)) {
        ++p;
    }
    return p;
}

// Consumes `word` only when it is a whole token, so "armed" does not match "arm".
bool consume(const char*& p, const char* word) {
    const size_t n = std::strlen(word);
    if (std::strncmp(p, word, n) != 0 || (p[n] != '\0' && !isSpace(p[n]))) {
        return false;
    }
    p = skipSpaces(p + n);
    return true;
}

bool parseNumber(const char* p, long minValue, long maxValue, int32_t& out) {
    if (*p == '\0') {
        return false;
    }
    char* end = nullptr;
    const long v = std::strtol(p, &end, 10);
    if (end == p || *skipSpaces(end) != '\0' || v < minValue || v > maxValue) {
        return false;
    }
    out = static_cast<int32_t>(v);
    return true;
}

}  // namespace

Command parseCommand(const char* line) {
    const char* p = skipSpaces(line);
    if (*p == '\0') {
        return {CommandKind::Empty, 0};
    }

    // Each attempt starts from the line start: a failed consume() must not leak its progress into
    // the next attempt, otherwise "arm mute" would be read as "mute".
    const auto bare = [line](const char* word, CommandKind kind, Command& out) {
        const char* q = skipSpaces(line);
        if (consume(q, word) && *q == '\0') {
            out = {kind, 0};
            return true;
        }
        return false;
    };

    Command cmd{CommandKind::Unknown, 0};
    if (bare("help", CommandKind::Help, cmd) || bare("status", CommandKind::Status, cmd) ||
        bare("arm", CommandKind::Arm, cmd) || bare("disarm", CommandKind::Disarm, cmd) ||
        bare("mute", CommandKind::Mute, cmd) || bare("unmute", CommandKind::Unmute, cmd) ||
        bare("ack", CommandKind::Acknowledge, cmd) || bare("test", CommandKind::TestAlarm, cmd)) {
        return cmd;
    }

    p = skipSpaces(line);
    if (consume(p, "cal")) {
        if (consume(p, "on") && *p == '\0') {
            return {CommandKind::CalibrationOn, 0};
        }
        p = skipSpaces(line);
        consume(p, "cal");
        if (consume(p, "off") && *p == '\0') {
            return {CommandKind::CalibrationOff, 0};
        }
        return cmd;
    }

    p = skipSpaces(line);
    int32_t value = 0;
    if (consume(p, "wet") && parseNumber(p, 0, 100000, value)) {
        return {CommandKind::SetWetThreshold, value};
    }
    p = skipSpaces(line);
    if (consume(p, "touch") && parseNumber(p, 1, 65535, value)) {
        return {CommandKind::SetTouchThreshold, value};
    }
    return cmd;
}

}  // namespace wd
