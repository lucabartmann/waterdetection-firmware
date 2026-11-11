# ADR 0001: Hexagonal architecture (ports & adapters)

Status: accepted

## Context
The ATOM Lite has no usable on-chip debugger (the ESP32-PICO JTAG pins are not broken out).
Every debug cycle on hardware means flashing and reading serial output.

## Decision
Decision logic (state machine, debouncing, hysteresis, thresholds) lives in a pure C++17
`domain/` layer with no Arduino or ESP headers. Hardware is reached only through abstract
ports (`IMoistureSensor`, `ISiren`, `IStatusLed`, `ITouchButton`, `IClock`, `ISettingsStore`,
`INotifier`). Each port has an ESP32 adapter and a test fake. `main.cpp` is the composition
root and only wires things together.

## Consequences
- All behaviour is unit-testable natively on the Mac in milliseconds (`pio test -e native`).
- A little more indirection (virtual calls, one extra header per port) than a flat sketch.
