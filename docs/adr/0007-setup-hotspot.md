# ADR 0007: Setup hotspot is WPA2-protected and time-limited

Status: accepted

## Context
A gifted device runs in a foreign network, so credentials cannot be compiled in. The captive
portal needs an access point, and an open one would let anyone nearby read the credentials a
user types into it, or reconfigure the device.

## Decision
- The hotspot `Wasseralarm Setup` always uses WPA2 with a per-device random password
  (10 characters from a 32-symbol alphabet, ~50 bits), generated on first boot from the hardware
  RNG and stored in NVS.
- It opens only when there is no stored WiFi network, when none is reachable 45 s after boot,
  or after the 10 s button reset. It closes after 10 minutes and the device keeps retrying its
  stored network with backoff.
- The password is shown by the `secrets` serial command and whenever the hotspot opens. It is
  meant to be put on a label by whoever sets the device up.

## Alternatives considered
- *Open hotspot, only after a reset:* simpler for the user, but anyone in range during the window
  can capture the WiFi password. Rejected.
- *WPA2 with a fixed password:* the same for every device, effectively public once the repository is.
  Rejected.
- *Open only after a long button press:* would not satisfy "no known network after 45 s".

## Consequences
- After a power cut the router often boots slower than the device, so the hotspot may open for
  10 minutes on its own. It is protected, and the alarm keeps working; this is the cost of the
  45 s rule.
- Whoever has the label can reconfigure the device while the hotspot is open. Acceptable.
- Input is validated before it is stored (`app/device_config.cpp`), but the portal itself is plain
  HTTP on the closed AP.
