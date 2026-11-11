#include "adapters/esp32/esp32_platform.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_mac.h>
#include <esp_random.h>

#include <cstdio>
#include <cstring>

namespace wd {

namespace {
constexpr const char* kConfigNamespace = "wdcfg";
constexpr const char* kSettingsNamespace = "wd";
// The suffix is the layout version: bump it when DeviceConfig changes shape.
constexpr const char* kConfigKey = "cfg2";

void clearNamespace(const char* name) {
    Preferences prefs;
    if (prefs.begin(name, /*readOnly=*/false)) {
        prefs.clear();
        prefs.end();
    }
}
}  // namespace

uint32_t Esp32Random::next() {
    return esp_random();
}

void Esp32System::eraseAllConfiguration() {
    clearNamespace(kConfigNamespace);
    clearNamespace(kSettingsNamespace);
    // wifioff = true, eraseap = true: also forgets the stored WiFi network.
    WiFi.disconnect(true, true);
}

void Esp32System::restart() {
    ESP.restart();
}

DeviceConfig DeviceConfigStore::load() {
    DeviceConfig config;
    Preferences prefs;
    if (!prefs.begin(kConfigNamespace, /*readOnly=*/true)) {
        return config;
    }
    if (prefs.getBytesLength(kConfigKey) == sizeof config) {
        DeviceConfig loaded;
        prefs.getBytes(kConfigKey, &loaded, sizeof loaded);
        // Stored bytes are not trusted: force termination so a damaged blob cannot make later
        // string handling run past the buffers.
        loaded.mqttHost[sizeof loaded.mqttHost - 1] = '\0';
        loaded.mqttUser[sizeof loaded.mqttUser - 1] = '\0';
        loaded.mqttPassword[sizeof loaded.mqttPassword - 1] = '\0';
        loaded.ntfyServer[sizeof loaded.ntfyServer - 1] = '\0';
        loaded.ntfyTopic[sizeof loaded.ntfyTopic - 1] = '\0';
        loaded.otaPassword[sizeof loaded.otaPassword - 1] = '\0';
        loaded.apPassword[sizeof loaded.apPassword - 1] = '\0';
        config = loaded;
    }
    prefs.end();
    return config;
}

bool DeviceConfigStore::save(const DeviceConfig& config) {
    Preferences prefs;
    if (!prefs.begin(kConfigNamespace, /*readOnly=*/false)) {
        return false;
    }
    const size_t written = prefs.putBytes(kConfigKey, &config, sizeof config);
    prefs.end();
    return written == sizeof config;
}

void makeDeviceId(char* out, size_t size) {
    uint8_t mac[6]{};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    std::snprintf(out, size, "wd-%02x%02x%02x", mac[3], mac[4], mac[5]);
}

}  // namespace wd
