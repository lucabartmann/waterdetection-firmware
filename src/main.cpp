// Composition root: wiring only. No decisions live here.
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "adapters/esp32/connectivity.h"
#include "adapters/esp32/esp32_adapters.h"
#include "adapters/esp32/esp32_mqtt_link.h"
#include "adapters/esp32/esp32_platform.h"
#include "adapters/esp32/esp32_push_sender.h"
#include "adapters/esp32/improv_serial.h"
#include "app/composite_notifier.h"
#include "app/ha_bridge.h"
#include "app/log_notifier.h"
#include "app/ntfy_notifier.h"
#include "app/version.h"
#include "app/water_alarm_app.h"

namespace {

// Static storage wherever the constructor needs no runtime information: no ownership to manage.
wd::Esp32Clock systemClock;
wd::Esp32MoistureSensor sensor;
wd::Esp32TouchButton touch;
wd::Esp32PushButton button;
wd::Esp32Siren siren;
wd::Esp32StatusLed led;
wd::Esp32SettingsStore store;
wd::Esp32Random hardwareRandom;
wd::Esp32System systemControl;
wd::DeviceConfigStore configStore;
wd::SerialLog serialLog;
wd::ImprovSerial improv{serialLog};
wd::SerialConsole console{improv};
wd::Esp32PushSender pushSender;
wd::Esp32MqttLink mqtt;
wd::Connectivity connectivity{systemControl, serialLog, hardwareRandom, improv};

wd::LogNotifier logNotifier{serialLog};
wd::NtfyNotifier ntfyNotifier{pushSender};
wd::CompositeNotifier notifier;

wd::WaterAlarmApp app{wd::Ports{systemClock, sensor, touch, button, siren, led, store, notifier,
                                serialLog, systemControl}};

wd::DeviceConfig config;
char deviceId[16];
wd::HaBridge* bridge = nullptr;  // Needs the device id, so it is created in setup() and kept.

void printSecrets() {
    char line[96];
    std::snprintf(line, sizeof line, "setup hotspot : %s / password %s", "Wasseralarm Setup",
                  config.apPassword);
    serialLog.line(line);
    std::snprintf(line, sizeof line, "ota password  : %s", config.otaPassword);
    serialLog.line(line);
    std::snprintf(line, sizeof line, "ntfy topic    : %s",
                  config.ntfyTopic[0] ? config.ntfyTopic : "(off)");
    serialLog.line(line);
}

// Commands that need the device configuration live here; everything else is the app's.
void handleLine(const char* line) {
    if (std::strcmp(line, "secrets") == 0) {
        printSecrets();
        return;
    }
    app.execute(wd::parseCommand(line));
}

}  // namespace

void setup() {
    Serial.begin(115200);

    char banner[80];
    std::snprintf(banner, sizeof banner, "boot: firmware %s, reset reason = %s",
                  wd::kFirmwareVersion, wd::resetReasonName());
    serialLog.line(banner);

    wd::makeDeviceId(deviceId, sizeof deviceId);
    sensor.begin();
    siren.begin();
    button.begin();

    // The radio must be on before secrets are generated: esp_random() is only truly random then.
    connectivity.startRadio(deviceId);
    config = configStore.load();
    if (wd::ensureGeneratedSecrets(config, hardwareRandom)) {
        configStore.save(config);
        serialLog.line("first boot: generated device secrets (re-print any time with 'secrets')");
        printSecrets();
    }

    notifier.add(logNotifier);
    if (pushSender.begin(config)) {
        notifier.add(ntfyNotifier);
    }

    wd::MqttTopics topics;
    wd::buildTopics(deviceId, topics);
    if (mqtt.begin(config, deviceId, topics.availability)) {
        bridge = new wd::HaBridge(mqtt, app, deviceId, wd::kFirmwareVersion);
    }

    app.begin(wd::resetReasonName());
    connectivity.begin(config, configStore, deviceId);
    serialLog.line("ready, type 'help' for console commands");

    // Subscribes the Arduino loop task to the task watchdog (5 s, panic = reset). The core feeds
    // it once per loop() iteration, so a blocked loop reboots the device.
    enableLoopWDT();
}

void loop() {
    app.step();
    connectivity.step();
    mqtt.setNetworkUp(connectivity.online());
    if (bridge != nullptr) {
        bridge->step(systemClock.now());
    }
    if (const char* line = console.poll()) {
        handleLine(line);
    }
}
