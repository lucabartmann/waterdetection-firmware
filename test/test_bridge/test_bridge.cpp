#include <unity.h>

#include <string>

#include "app/ha_bridge.h"
#include "app/ntfy_notifier.h"
#include "fakes/rig.h"

using namespace wd;
using namespace wd::fakes;

void setUp() {}
void tearDown() {}

namespace {

struct BridgeRig : Rig {
    FakeMqttLink link;
    HaBridge bridge{link, app, "wd-a1b2c3", "1.2.3"};

    void connect() {
        link.connect();
        clock.set(1000);
        bridge.step(clock.now());
    }
    void stepAt(uint32_t ms) {
        clock.set(ms);
        bridge.step(clock.now());
    }
};

// Cheap structural check: balanced braces/brackets and an even number of quotes. Enough to catch
// the truncation and formatting mistakes snprintf-built JSON is prone to.
bool looksLikeJsonObject(const std::string& s) {
    if (s.size() < 2 || s.front() != '{' || s.back() != '}') {
        return false;
    }
    int braces = 0;
    int brackets = 0;
    int quotes = 0;
    for (char c : s) {
        braces += c == '{' ? 1 : c == '}' ? -1 : 0;
        brackets += c == '[' ? 1 : c == ']' ? -1 : 0;
        quotes += c == '"' ? 1 : 0;
    }
    return braces == 0 && brackets == 0 && quotes % 2 == 0;
}

bool contains(const std::string& s, const char* needle) {
    return s.find(needle) != std::string::npos;
}

}  // namespace

static void topicsRejectUnsafeDeviceIds() {
    MqttTopics t;
    TEST_ASSERT_TRUE(buildTopics("wd-a1b2c3", t));
    TEST_ASSERT_EQUAL_STRING("waterdetection/wd-a1b2c3/state", t.state);
    TEST_ASSERT_FALSE(buildTopics("", t));
    TEST_ASSERT_FALSE(buildTopics("Has Space", t));
    TEST_ASSERT_FALSE(buildTopics("quo\"te", t));
    TEST_ASSERT_FALSE(buildTopics("UPPER", t));
}

static void bridgeWithUnsafeIdStaysInert() {
    Rig r;
    FakeMqttLink link;
    HaBridge bridge{link, r.app, "bad id", "1"};
    TEST_ASSERT_FALSE(bridge.valid());
    link.connect();
    bridge.step(Milliseconds{0});
    TEST_ASSERT_EQUAL_INT(0, static_cast<int>(link.published.size()));
}

static void nothingIsPublishedWhileDisconnected() {
    BridgeRig r;
    r.app.begin();
    r.stepAt(1000);
    TEST_ASSERT_EQUAL_INT(0, static_cast<int>(r.link.published.size()));
}

static void connectSubscribesAndPublishesDiscovery() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    TEST_ASSERT_EQUAL_INT(5, static_cast<int>(r.link.subscribed.size()));
    int discovery = 0;
    for (const Published& p : r.link.published) {
        if (p.topic.rfind("homeassistant/", 0) == 0) {
            ++discovery;
            TEST_ASSERT_TRUE(p.retain);
            TEST_ASSERT_TRUE(looksLikeJsonObject(p.payload));
            TEST_ASSERT_TRUE(contains(p.payload, "\"unique_id\":\"wd-a1b2c3_"));
            TEST_ASSERT_TRUE(contains(
                p.payload, "\"availability_topic\":\"waterdetection/wd-a1b2c3/availability\""));
            TEST_ASSERT_TRUE(contains(p.payload, "\"identifiers\":[\"wd-a1b2c3\"]"));
        }
    }
    TEST_ASSERT_EQUAL_INT(9, discovery);
    TEST_ASSERT_NOT_NULL(r.link.last("homeassistant/binary_sensor/wd-a1b2c3/water/config"));
    TEST_ASSERT_TRUE(
        contains(r.link.last("homeassistant/binary_sensor/wd-a1b2c3/water/config")->payload,
                 "\"device_class\":\"moisture\""));
}

static void connectPublishesRetainedOnlineAndState() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    const Published* online = r.link.last("waterdetection/wd-a1b2c3/availability");
    TEST_ASSERT_NOT_NULL(online);
    TEST_ASSERT_EQUAL_STRING("online", online->payload.c_str());
    TEST_ASSERT_TRUE(online->retain);
    const Published* state = r.link.last("waterdetection/wd-a1b2c3/state");
    TEST_ASSERT_NOT_NULL(state);
    TEST_ASSERT_TRUE(state->retain);
    TEST_ASSERT_TRUE(looksLikeJsonObject(state->payload));
    TEST_ASSERT_TRUE(contains(state->payload, "\"sensor_mv\":null"));
    TEST_ASSERT_TRUE(contains(state->payload, "\"armed\":true"));
    TEST_ASSERT_TRUE(contains(state->payload, "\"state\":\"dry\""));
}

static void statePublishedOnChangeOnly() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    const std::string topic = "waterdetection/wd-a1b2c3/state";
    const int base = r.link.countFor(topic);
    r.stepAt(2000);
    r.stepAt(3000);
    TEST_ASSERT_EQUAL_INT(base, r.link.countFor(topic));
    r.app.setArmed(false);
    r.stepAt(4000);
    TEST_ASSERT_EQUAL_INT(base + 1, r.link.countFor(topic));
    TEST_ASSERT_TRUE(contains(r.link.last(topic)->payload, "\"armed\":false"));
}

static void sensorValueAppearsInState() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    r.sampleAt(2000, 123);
    r.stepAt(2000);
    TEST_ASSERT_TRUE(
        contains(r.link.last("waterdetection/wd-a1b2c3/state")->payload, "\"sensor_mv\":123"));
}

static void stateIsRepublishedPeriodically() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    const std::string topic = "waterdetection/wd-a1b2c3/state";
    const int base = r.link.countFor(topic);
    r.stepAt(1000 + HaBridge::kRepublishMs - 1);
    TEST_ASSERT_EQUAL_INT(base, r.link.countFor(topic));
    r.stepAt(1000 + HaBridge::kRepublishMs);
    TEST_ASSERT_EQUAL_INT(base + 1, r.link.countFor(topic));
}

static void reconnectRepublishesDiscoveryAndAvailability() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    const int before = r.link.countFor("waterdetection/wd-a1b2c3/availability");
    r.link.disconnect();
    r.stepAt(5000);
    r.connect();
    TEST_ASSERT_EQUAL_INT(before + 1, r.link.countFor("waterdetection/wd-a1b2c3/availability"));
}

static void armedAndMutedCommandsWork() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    r.link.receive("waterdetection/wd-a1b2c3/armed/set", "OFF");
    r.stepAt(2000);
    TEST_ASSERT_FALSE(r.app.machine().armed());
    r.link.receive("waterdetection/wd-a1b2c3/armed/set", "ON");
    r.link.receive("waterdetection/wd-a1b2c3/siren_muted/set", "ON");
    r.stepAt(3000);
    TEST_ASSERT_TRUE(r.app.machine().armed());
    TEST_ASSERT_TRUE(r.app.machine().sirenMuted());
}

static void garbagePayloadsAndUnknownTopicsAreIgnored() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    r.link.receive("waterdetection/wd-a1b2c3/armed/set", "maybe");
    r.link.receive("waterdetection/wd-a1b2c3/armed/set", "off");  // Case-sensitive on purpose.
    r.link.receive("waterdetection/other/armed/set", "OFF");
    r.link.receive("waterdetection/wd-a1b2c3/wet_threshold/set", "abc");
    r.link.receive("waterdetection/wd-a1b2c3/wet_threshold/set", "-5");
    r.link.receive("waterdetection/wd-a1b2c3/acknowledge/set", "ON");
    r.stepAt(2000);
    TEST_ASSERT_TRUE(r.app.machine().armed());
    TEST_ASSERT_TRUE(r.app.settings().wetThreshold == Threshold{});
}

static void thresholdAcceptsHomeAssistantFloatFormat() {
    BridgeRig r;
    r.app.begin();
    r.connect();
    r.link.receive("waterdetection/wd-a1b2c3/wet_threshold/set", "450.0");
    r.stepAt(2000);
    TEST_ASSERT_TRUE(r.app.settings().wetThreshold == Threshold{Millivolts{450}});
    TEST_ASSERT_EQUAL_INT(1, r.store.saveCount);
}

static void acknowledgeAndTestButtons() {
    BridgeRig r;
    r.raiseAlarm();
    r.connect();
    r.link.receive("waterdetection/wd-a1b2c3/acknowledge/set", "PRESS");
    r.stepAt(11000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(State::Acknowledged),
                          static_cast<int>(r.app.machine().state()));
    r.link.receive("waterdetection/wd-a1b2c3/test_alarm/set", "PRESS");
    r.stepAt(12000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(State::Test), static_cast<int>(r.app.machine().state()));
}

static void ntfyPushesAlarmsUrgentAndStaysQuietOnOwnActions() {
    FakePushSender sender;
    NtfyNotifier n{sender};
    n.notify(Event::AlarmAcknowledged);
    n.notify(Event::TestStarted);
    n.notify(Event::TestEnded);
    TEST_ASSERT_EQUAL_INT(0, static_cast<int>(sender.sent.size()));
    n.notify(Event::AlarmRaised);
    TEST_ASSERT_EQUAL_INT(1, static_cast<int>(sender.sent.size()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PushPriority::Urgent),
                          static_cast<int>(sender.sent[0].priority));
}

static void ntfyAnnouncesDisarmAndRebootWithReason() {
    FakePushSender sender;
    NtfyNotifier n{sender};
    n.audit(AuditEvent::Disarmed, "");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PushPriority::High),
                          static_cast<int>(sender.sent.back().priority));
    n.audit(AuditEvent::Booted, "brownout");
    TEST_ASSERT_TRUE(contains(sender.sent.back().message, "brownout"));
    const size_t before = sender.sent.size();
    n.audit(AuditEvent::Unmuted, "");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(before), static_cast<int>(sender.sent.size()));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(topicsRejectUnsafeDeviceIds);
    RUN_TEST(bridgeWithUnsafeIdStaysInert);
    RUN_TEST(nothingIsPublishedWhileDisconnected);
    RUN_TEST(connectSubscribesAndPublishesDiscovery);
    RUN_TEST(connectPublishesRetainedOnlineAndState);
    RUN_TEST(statePublishedOnChangeOnly);
    RUN_TEST(sensorValueAppearsInState);
    RUN_TEST(stateIsRepublishedPeriodically);
    RUN_TEST(reconnectRepublishesDiscoveryAndAvailability);
    RUN_TEST(armedAndMutedCommandsWork);
    RUN_TEST(garbagePayloadsAndUnknownTopicsAreIgnored);
    RUN_TEST(thresholdAcceptsHomeAssistantFloatFormat);
    RUN_TEST(acknowledgeAndTestButtons);
    RUN_TEST(ntfyPushesAlarmsUrgentAndStaysQuietOnOwnActions);
    RUN_TEST(ntfyAnnouncesDisarmAndRebootWithReason);
    return UNITY_END();
}
