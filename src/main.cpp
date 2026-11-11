// Composition root: wiring only. No decisions live here.
#include <Arduino.h>

#include <cstdio>

#include "adapters/esp32/esp32_adapters.h"
#include "app/log_notifier.h"
#include "app/water_alarm_app.h"

namespace {

// Everything lives in static storage: no heap allocation after boot, no ownership to manage.
wd::Esp32Clock clock;
wd::Esp32MoistureSensor sensor;
wd::Esp32TouchButton touch;
wd::Esp32PushButton button;
wd::Esp32Siren siren;
wd::Esp32StatusLed led;
wd::Esp32SettingsStore store;
wd::SerialLog serialLog;
wd::LogNotifier notifier{serialLog};
wd::SerialConsole console;
wd::WaterAlarmApp app{
    wd::Ports{clock, sensor, touch, button, siren, led, store, notifier, serialLog}};

}  // namespace

void setup() {
    Serial.begin(115200);

    char banner[64];
    std::snprintf(banner, sizeof banner, "boot: reset reason = %s", wd::resetReasonName());
    serialLog.line(banner);

    sensor.begin();
    siren.begin();
    button.begin();
    app.begin();
    serialLog.line("ready, type 'help' for console commands");

    // Subscribes the Arduino loop task to the task watchdog (5 s, panic = reset). The core feeds
    // it once per loop() iteration, so a blocked loop reboots the device.
    enableLoopWDT();
}

void loop() {
    app.step();
    if (const char* line = console.poll()) {
        app.execute(wd::parseCommand(line));
    }
}
