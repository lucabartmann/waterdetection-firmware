#pragma once

namespace wd {

// Overridden in CI with -DFIRMWARE_VERSION="..." for tagged releases.
#ifdef FIRMWARE_VERSION
inline constexpr const char* kFirmwareVersion = FIRMWARE_VERSION;
#else
inline constexpr const char* kFirmwareVersion = "0.1.0-dev";
#endif

}  // namespace wd
