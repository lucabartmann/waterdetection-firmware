#include "adapters/esp32/connectivity.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include <cstdio>
#include <cstring>

#include "adapters/esp32/esp32_platform.h"

namespace wd {

namespace {
constexpr const char* kPortalName = "Wasseralarm Setup";
constexpr uint32_t kRestartAfterSaveMs = 20000;

bool reached(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;  // Wrap-safe.
}
}  // namespace

Connectivity::Connectivity(ISystem& system, ILog& log, IRandom& random, ImprovSerial& improv)
    : system_(system), log_(log), random_(random), improv_(improv) {}

void Connectivity::startRadio(const char* hostname) {
    WiFi.persistent(true);  // Credentials entered via portal or Improv survive resets.
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(hostname);
    // Reconnects are scheduled here with backoff; the stack's own immediate retries would defeat
    // it.
    WiFi.setAutoReconnect(false);
}

void Connectivity::begin(DeviceConfig& config, DeviceConfigStore& store, const char* hostname) {
    config_ = &config;
    store_ = &store;
    bootAtMs_ = static_cast<uint32_t>(millis());

    char port[8];
    std::snprintf(port, sizeof port, "%u", static_cast<unsigned>(config.mqttPort));

    // Allocated once at boot and kept for the device's lifetime; the portal is rarely used and
    // WiFiManager manages its own buffers.
    portal_ = new WiFiManager();
    fields_[0] = new WiFiManagerParameter("mqtt_host", "MQTT host (empty = off)", config.mqttHost,
                                          sizeof config.mqttHost - 1);
    fields_[1] = new WiFiManagerParameter("mqtt_port", "MQTT port", port, 5);
    fields_[2] =
        new WiFiManagerParameter("mqtt_tls", "MQTT over TLS (y/n)", config.mqttTls ? "y" : "n", 1);
    fields_[3] = new WiFiManagerParameter("mqtt_user", "MQTT user", config.mqttUser,
                                          sizeof config.mqttUser - 1);
    // Never echoed back; leaving it empty keeps the stored password.
    fields_[4] = new WiFiManagerParameter("mqtt_pass", "MQTT password (empty = keep)", "",
                                          sizeof config.mqttPassword - 1, "type=\"password\"");
    fields_[5] = new WiFiManagerParameter("ntfy_server", "ntfy server (https)", config.ntfyServer,
                                          sizeof config.ntfyServer - 1);
    fields_[6] = new WiFiManagerParameter("ntfy_topic", "ntfy topic (empty = off)",
                                          config.ntfyTopic, sizeof config.ntfyTopic - 1);
    fields_[7] = new WiFiManagerParameter("ota_pass", "OTA update password", config.otaPassword,
                                          sizeof config.otaPassword - 1);
    for (WiFiManagerParameter* field : fields_) {
        portal_->addParameter(field);
    }

    // One page for everything: network scan, WiFi password and the fields above.
    static const char* menu[] = {"wifi", "exit"};
    portal_->setMenu(menu, 2);
    portal_->setTitle(kPortalName);
    portal_->setShowInfoUpdate(false);
    portal_->setShowInfoErase(false);
    portal_->setConfigPortalBlocking(false);
    portal_->setSaveParamsCallback([this]() { onParamsSaved(); });
    portal_->setHostname(hostname);

    WiFi.begin();  // Uses the stored network, if any.
    log_.line("wifi: connecting to the stored network");
    if (!portal_->getWiFiIsSaved()) {
        // Nothing to wait for on a fresh or reset device.
        openPortal(bootAtMs_);
    }
}

void Connectivity::openPortal(uint32_t now) {
    phase_ = Phase::Portal;
    portalOpenedAtMs_ = now;
    portal_->startConfigPortal(kPortalName, config_->apPassword);
    char line[96];
    std::snprintf(line, sizeof line, "setup: hotspot \"%s\" open for 10 min, WPA2 password: %s",
                  kPortalName, config_->apPassword);
    log_.line(line);
}

void Connectivity::closePortal() {
    if (portal_->getConfigPortalActive()) {
        portal_->stopConfigPortal();
    }
}

void Connectivity::goOnline(uint32_t now) {
    (void)now;
    phase_ = Phase::Online;
    backoff_.reset();
    reconnectScheduled_ = false;
    char line[64];
    std::snprintf(line, sizeof line, "wifi: online, ip %s", WiFi.localIP().toString().c_str());
    log_.line(line);
    startOta();
}

void Connectivity::scheduleReconnect(uint32_t now) {
    reconnectScheduled_ = true;
    reconnectAtMs_ = now + backoff_.nextDelay(random_.next()).value();
}

void Connectivity::startOta() {
    if (otaStarted_ || config_->otaPassword[0] == '\0') {
        return;
    }
    ArduinoOTA.setHostname(WiFi.getHostname());
    ArduinoOTA.setPassword(config_->otaPassword);
    ArduinoOTA.onStart([this]() { log_.line("ota: update starting"); });
    ArduinoOTA.onEnd([this]() { log_.line("ota: update finished, rebooting"); });
    ArduinoOTA.onError([this](ota_error_t) { log_.line("ota: update failed"); });
    ArduinoOTA.begin();
    otaStarted_ = true;
    log_.line("ota: ready (password protected)");
}

void Connectivity::onParamsSaved() {
    const ConfigInput input{fields_[0]->getValue(), fields_[1]->getValue(), fields_[2]->getValue(),
                            fields_[3]->getValue(), fields_[4]->getValue(), fields_[5]->getValue(),
                            fields_[6]->getValue(), fields_[7]->getValue()};
    DeviceConfig candidate = *config_;
    const ConfigError error = applyInput(candidate, input);
    if (error != ConfigError::None) {
        // WiFiManager has no way to report a field error on its result page; the serial log is
        // the only place this is visible. The old configuration stays in force.
        char line[96];
        std::snprintf(line, sizeof line, "setup: rejected, %s", toString(error));
        log_.line(line);
        return;
    }
    *config_ = candidate;
    store_->save(*config_);
    restartPending_ = true;
    restartAtMs_ = static_cast<uint32_t>(millis()) + kRestartAfterSaveMs;
    log_.line("setup: saved, restarting once the network is up");
}

void Connectivity::step() {
    const uint32_t now = static_cast<uint32_t>(millis());
    improv_.step(now);
    const bool up = WiFi.status() == WL_CONNECTED;

    if (restartPending_ && (up || reached(now, restartAtMs_))) {
        restartPending_ = false;
        system_.restart();
    }

    switch (phase_) {
        case Phase::Connecting:
            if (up) {
                goOnline(now);
            } else if (now - bootAtMs_ >= kConnectWindowMs) {
                openPortal(now);
            }
            break;
        case Phase::Portal:
            portal_->process();
            if (up) {
                closePortal();
                goOnline(now);
            } else if (now - portalOpenedAtMs_ >= kPortalWindowMs) {
                closePortal();
                phase_ = Phase::Offline;
                scheduleReconnect(now);
                log_.line("setup: hotspot closed, retrying the stored network");
            }
            break;
        case Phase::Online:
            if (!up) {
                phase_ = Phase::Offline;
                scheduleReconnect(now);
                log_.line("wifi: connection lost");
            } else {
                ArduinoOTA.handle();
            }
            break;
        case Phase::Offline:
            if (up) {
                goOnline(now);
            } else if (reconnectScheduled_ && reached(now, reconnectAtMs_)) {
                WiFi.reconnect();
                scheduleReconnect(now);
            }
            break;
    }

    // Confirms the running image once it has stayed up for a minute. Until then the bootloader
    // can roll back to the previous image if this one crash-loops or hangs. Deliberately not
    // tied to network state: a router outage during an update must not discard a good image.
    if (!markedValid_ && now - bootAtMs_ >= kMarkValidAfterMs) {
        markedValid_ = true;
        if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
            log_.line("ota: running image confirmed");
        }
    }
}

}  // namespace wd
