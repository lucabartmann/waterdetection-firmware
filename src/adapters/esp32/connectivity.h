#pragma once

#include <WiFiManager.h>

#include <cstdint>

#include "adapters/esp32/improv_serial.h"
#include "app/device_config.h"
#include "domain/backoff.h"
#include "ports/ports.h"

namespace wd {

class DeviceConfigStore;

// Owns the network lifecycle: station connection with backoff, the setup portal, OTA and the
// rollback confirmation. Everything is polled from loop(); nothing here blocks.
//
// Flow: try the stored network. With none stored, or none reachable within 45 s of boot, open the
// WPA2-protected "Wasseralarm Setup" hotspot for 10 minutes. The alarm logic keeps running the
// whole time: setup never takes the device out of service.
class Connectivity {
public:
    enum class Phase : uint8_t { Connecting, Portal, Online, Offline };

    static constexpr uint32_t kConnectWindowMs = 45000;
    static constexpr uint32_t kPortalWindowMs = 600000;
    static constexpr uint32_t kMarkValidAfterMs = 60000;

    Connectivity(ISystem& system, ILog& log, IRandom& random, ImprovSerial& improv);

    // Starts the radio (also seeds the hardware RNG) without connecting yet.
    void startRadio(const char* hostname);
    // Call after startRadio(): config is final, so the portal can show it and OTA can use it.
    void begin(DeviceConfig& config, DeviceConfigStore& store, const char* hostname);
    void step();

    bool online() const { return phase_ == Phase::Online; }
    Phase phase() const { return phase_; }

private:
    void openPortal(uint32_t now);
    void closePortal();
    void goOnline(uint32_t now);
    void scheduleReconnect(uint32_t now);
    void onParamsSaved();
    void startOta();

    ISystem& system_;
    ILog& log_;
    IRandom& random_;
    ImprovSerial& improv_;
    DeviceConfig* config_{nullptr};
    DeviceConfigStore* store_{nullptr};
    WiFiManager* portal_{nullptr};  // Created once at boot, never freed.
    WiFiManagerParameter* fields_[8]{};

    Phase phase_{Phase::Connecting};
    uint32_t bootAtMs_{0};
    uint32_t portalOpenedAtMs_{0};
    uint32_t reconnectAtMs_{0};
    bool reconnectScheduled_{false};
    bool otaStarted_{false};
    bool markedValid_{false};
    bool restartPending_{false};
    uint32_t restartAtMs_{0};
    Backoff backoff_{Milliseconds{2000}, Milliseconds{300000}};
};

}  // namespace wd
