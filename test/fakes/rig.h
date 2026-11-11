#pragma once

#include "app/water_alarm_app.h"
#include "fakes/fakes.h"

namespace wd::fakes {

// Whole application wired to fakes. One per test: constructing it is the test's "setUp".
struct Rig {
    FakeClock clock;
    FakeMoistureSensor sensor;
    FakeTouchButton touch;
    FakePushButton button;
    FakeSiren siren;
    FakeStatusLed led;
    FakeSettingsStore store;
    FakeNotifier notifier;
    FakeLog log;
    FakeSystem system;
    WaterAlarmApp app{
        Ports{clock, sensor, touch, button, siren, led, store, notifier, log, system}};

    void sampleAt(uint32_t ms, int mv) {
        clock.set(ms);
        sensor.push(mv);
        app.step();
    }
    void raiseAlarm() {
        app.begin();
        sampleAt(0, 500);
        sampleAt(5000, 500);
        sampleAt(10000, 500);
    }
};

}  // namespace wd::fakes
