# C++ for Java / Go / PHP developers

Only what is new to you, with examples from this repository. Architecture, DI, mocks and state
machines need no explanation here.

## Files: header and implementation
A Java class is one file. A C++ class is split: the **header** (`.h`) declares it, the **source**
(`.cpp`) defines it. Other files `#include` the header, which is textual copy-paste done by the
preprocessor, not an import. Consequences:

- `#pragma once` at the top of every header stops it being pasted twice. Think of it as
  "idempotent import".
- Each `.cpp` is compiled alone into an object file; the **linker** joins them. "undefined
  reference" is a link error: you declared something and never defined it (or forgot to compile
  that file). Java has no equivalent step.
- Small functions and templates may live in the header (`domain/units.h`) because the compiler
  needs their bodies at every use site.

See `src/domain/touch_gesture.h` (declaration) and `touch_gesture.cpp` (definition).

## Namespaces, not packages
`namespace wd { ... }` groups names; there is no directory-to-package mapping. `wd::Threshold` is
`Threshold` in the `wd` namespace.

## Interfaces are abstract classes
```cpp
class ISiren {
public:
    virtual ~ISiren() = default;
    virtual void setOn(bool on) = 0;   // "= 0" means abstract, like an interface method
};
class Esp32Siren : public ISiren {
    void setOn(bool on) override;      // `override` is checked by the compiler, use it always
};
```
The **virtual destructor** matters: deleting through a base pointer would otherwise skip the
derived destructor. Every class meant to be inherited from gets one. See `src/ports/ports.h`.

## References, pointers, values
- **Values are copied by default.** `Settings b = a;` copies the struct, unlike Java's reference
  assignment. Pass big things by reference to avoid copies: `const Settings& s`.
- A **reference** (`T&`) is an alias that can't be null or reseated. We inject collaborators as
  references (`IClock& clock`): "must exist" is part of the type. See `Ports` in `app/water_alarm_app.h`.
- A **pointer** (`T*`) can be null. We use them for optional things (`HaBridge* bridge`) and C APIs.
- `const` is a promise the compiler enforces: `const char*` is a read-only string,
  `bool armed() const` promises not to modify the object. Java's `final` is shallower.

## No garbage collector: lifetime is scope
Objects live exactly as long as their scope. When a local goes out of scope its destructor runs
immediately and deterministically. This is **RAII**, the C++ answer to try-with-resources and
Go's `defer`: acquire in the constructor, release in the destructor, nothing to remember.

Here almost everything is a global with static lifetime (`src/main.cpp`), so there is no
ownership puzzle at all. The few `new` calls (WiFiManager, the HA bridge) happen once at boot and
are intentionally never freed. `std::unique_ptr<T>` is the owning pointer you'd reach for
otherwise; it deletes its object when it goes away.

Heap allocation after boot is avoided: a fragmented heap on a device that runs for months is a
reliability bug you can't debug without a debugger.

## No exceptions, no RTTI
Both are disabled (`-fno-exceptions -fno-rtti`): they cost flash and make failure paths
invisible. Errors are return values (`ConfigError`, `std::optional`, `bool`). Think Go, not Java.
`std::optional<T>` is `Optional<T>` without the allocation.

## Numbers bite
- `int` size varies; use `uint32_t`, `int32_t`. Unsigned arithmetic **wraps** silently:
  `millis()` rolls over after 49.7 days. `elapsed(now, since)` in `domain/units.h` is correct
  across the wrap; `now < deadline` is not.
- Out-of-bounds writes and use-after-free are *undefined behaviour*, not an exception. That is why
  strings are fixed buffers with explicit size checks (`device_config.cpp`) and `snprintf`, never
  `strcpy` on unchecked input.

## Strong types instead of primitives
`Quantity<Tag, T>` (`domain/units.h`) wraps a number so `Millivolts` and `Milliseconds` can't be
mixed. It costs nothing at runtime. It is the same idea as a Java record per unit, minus the object.

## Templates
`template <typename Tag, typename T> class Quantity` is generics, but resolved entirely at compile
time and generated per type (no erasure, no boxing).

## constexpr
`constexpr` values and functions are evaluated by the compiler when possible, which is how
`Threshold::kHysteresis` is a true constant. Tests can use them in `static_assert`.

## Build flags are part of the code
`-Wall -Wextra -Werror` makes every warning a build failure for our sources. In C++ many bugs are
only warnings; treating them as errors is the cheap safety net `-Werror` gives you.

## Embedded specifics
- **No debugger on this board.** Debugging is `Serial` prints plus unit tests. That is why the
  logic is hardware-free and tested natively (see `docs/adr/0001-hexagonal-architecture.md`).
- **`loop()` must not block.** The Arduino core calls it forever, and the task watchdog resets the
  chip if it doesn't return within 5 s. Long work goes into a FreeRTOS task.
- **FreeRTOS tasks and queues** are goroutines and channels: `xTaskCreate` ~ `go`, `xQueueSend` /
  `xQueueReceive` ~ `ch <-` / `<-ch`. State is shared by handing messages over (see
  `esp32_mqtt_link.cpp`), not by locking.
- **Flash vs RAM:** code lives in flash (4 MB, split into two OTA slots), data in 320 KB of RAM.
  `pio run` prints both usages at the end of every build.
