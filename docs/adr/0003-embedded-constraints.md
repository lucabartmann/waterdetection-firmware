# ADR 0003: Embedded constraints

Status: accepted

## Decision
- No exceptions, no RTTI (`-fno-exceptions -fno-rtti`).
- No dynamic allocation after boot; no `std::string` / `std::vector` in hot paths.
- `loop()` never blocks; `delay()` is allowed in `setup()` only.
- Every state transition is deterministic and driven solely by inputs and an injected clock.

## Rationale
Predictable memory and timing on a device that runs unattended and cannot be debugged on-chip.
Errors are reported via return values / status enums instead of exceptions.
