# ADR 0005: `armed` is not persisted

Status: accepted

## Context
The specification says both "`armed` defaults to on and is persisted" and "after reset the device
is armed". These conflict when the user disarms the device and power is later lost.

## Decision
Only the wet threshold and touch threshold are stored in NVS. `armed` and `siren_muted` always
start at their safe defaults (armed, not muted) after any reset. Disarming lasts until the next
reset.

## Consequences
A forgotten disarm cannot outlive a power cycle. Anyone who wants a device to stay disarmed
across resets cannot; that is intended for a safety device.
