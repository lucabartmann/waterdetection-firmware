# ADR 0002: Tactical DDD only, no full DDD

Status: accepted

## Decision
We use strong-typedef value objects (`Millivolts`, `Threshold`, `Milliseconds`) and a
ubiquitous language (`armed`, `acknowledged`, `muted`, `wet`, `testAlarm`). We do not use
aggregates, repositories or bounded contexts.

## Rationale
The firmware is roughly 1000 lines with a single state machine. Aggregates and repositories
would add ceremony without protecting any invariant that the state machine does not already own.
Value objects, in contrast, prevent real unit mix-ups (mV vs. V, ms vs. s) at compile time.
