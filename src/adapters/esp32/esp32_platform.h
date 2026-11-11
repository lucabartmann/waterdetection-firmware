#pragma once

#include "app/device_config.h"
#include "ports/ports.h"

namespace wd {

// Hardware RNG. Only truly random while the radio is on, so secrets must be generated after
// WiFi has been started (see main.cpp).
class Esp32Random : public IRandom {
public:
    uint32_t next() override;
};

class Esp32System : public ISystem {
public:
    void eraseAllConfiguration() override;
    void restart() override;
};

// DeviceConfig as one versioned blob. A size mismatch after a firmware change falls back to
// defaults instead of reinterpreting stale bytes.
class DeviceConfigStore {
public:
    DeviceConfig load();
    bool save(const DeviceConfig& config);
};

// "wd-" plus the last three bytes of the factory MAC: stable, unique enough, safe in topics.
void makeDeviceId(char* out, size_t size);

}  // namespace wd
