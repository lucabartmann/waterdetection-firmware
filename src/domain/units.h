#pragma once

#include <cstdint>

namespace wd {

// Strong typedef: the compiler refuses to mix millivolts with milliseconds, which a plain `int`
// would silently allow. Zero runtime cost, think of it as a Java record around a primitive.
template <typename Tag, typename T>
class Quantity {
public:
    constexpr Quantity() = default;
    constexpr explicit Quantity(T value) : value_(value) {}
    constexpr T value() const { return value_; }

    friend constexpr bool operator==(Quantity a, Quantity b) { return a.value_ == b.value_; }
    friend constexpr bool operator!=(Quantity a, Quantity b) { return a.value_ != b.value_; }
    friend constexpr bool operator<(Quantity a, Quantity b) { return a.value_ < b.value_; }
    friend constexpr bool operator<=(Quantity a, Quantity b) { return a.value_ <= b.value_; }
    friend constexpr bool operator>(Quantity a, Quantity b) { return a.value_ > b.value_; }
    friend constexpr bool operator>=(Quantity a, Quantity b) { return a.value_ >= b.value_; }

private:
    T value_{};
};

struct MillivoltsTag {};
struct MillisecondsTag {};

using Millivolts = Quantity<MillivoltsTag, int32_t>;
// Unsigned 32 bit on purpose: Arduino's millis() wraps after ~49.7 days.
using Milliseconds = Quantity<MillisecondsTag, uint32_t>;

// Wrap-safe: unsigned subtraction yields the correct difference across the 32 bit rollover.
constexpr Milliseconds elapsed(Milliseconds now, Milliseconds since) {
    return Milliseconds{static_cast<uint32_t>(now.value() - since.value())};
}

}  // namespace wd
