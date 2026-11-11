#include <unity.h>

#include <cstring>

#include "app/device_config.h"
#include "fakes/fakes.h"

using namespace wd;
using namespace wd::fakes;

void setUp() {}
void tearDown() {}

namespace {
ConfigInput valid() {
    return {
        "homeassistant.local",  "1883",          "n", "mqtt-user", "s3cret pass", "https://ntfy.sh",
        "abcdefghijklmnop2345", "ota-pass-12345"};
}
}  // namespace

static void acceptsAValidForm() {
    DeviceConfig c;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::None),
                          static_cast<int>(applyInput(c, valid())));
    TEST_ASSERT_EQUAL_STRING("homeassistant.local", c.mqttHost);
    TEST_ASSERT_EQUAL_UINT16(1883, c.mqttPort);
    TEST_ASSERT_FALSE(c.mqttTls);
    TEST_ASSERT_EQUAL_STRING("abcdefghijklmnop2345", c.ntfyTopic);
}

static void tlsFlagIsParsed() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.mqttTls = "1";
    in.mqttPort = "8883";
    applyInput(c, in);
    TEST_ASSERT_TRUE(c.mqttTls);
    TEST_ASSERT_EQUAL_UINT16(8883, c.mqttPort);
}

static void emptyHostAndTopicDisableTheFeatures() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.mqttHost = "";
    in.ntfyTopic = "";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::None), static_cast<int>(applyInput(c, in)));
    TEST_ASSERT_EQUAL_STRING("", c.mqttHost);
    TEST_ASSERT_EQUAL_STRING("", c.ntfyTopic);
}

static void rejectedFormLeavesConfigUntouched() {
    DeviceConfig c;
    applyInput(c, valid());
    ConfigInput bad = valid();
    bad.mqttHost = "other.local";
    bad.ntfyTopic = "short";  // Rejected, and the earlier valid host must not be half-applied.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyTopic),
                          static_cast<int>(applyInput(c, bad)));
    TEST_ASSERT_EQUAL_STRING("homeassistant.local", c.mqttHost);
}

static void rejectsBadHostPortAndText() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.mqttHost = "bad host";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttHost),
                          static_cast<int>(applyInput(c, in)));
    in = valid();
    in.mqttHost = "a\"b";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttHost),
                          static_cast<int>(applyInput(c, in)));
    for (const char* port : {"0", "65536", "abc", "18x3", "-1"}) {
        in = valid();
        in.mqttPort = port;
        TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttPort),
                              static_cast<int>(applyInput(c, in)));
    }
    in = valid();
    in.mqttUser = "tab\there";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttUser),
                          static_cast<int>(applyInput(c, in)));
    in = valid();
    in.mqttPassword = "line\nbreak";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttPassword),
                          static_cast<int>(applyInput(c, in)));
}

static void rejectsOverlongValuesInsteadOfTruncating() {
    DeviceConfig c;
    ConfigInput in = valid();
    char longHost[80];
    std::memset(longHost, 'a', sizeof longHost - 1);
    longHost[sizeof longHost - 1] = '\0';
    in.mqttHost = longHost;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttHost),
                          static_cast<int>(applyInput(c, in)));
}

static void ntfyServerMustBeHttps() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.ntfyServer = "http://ntfy.sh";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyServer),
                          static_cast<int>(applyInput(c, in)));
    in.ntfyServer = "https://";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyServer),
                          static_cast<int>(applyInput(c, in)));
    in.ntfyServer = "https://evil\".example";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyServer),
                          static_cast<int>(applyInput(c, in)));
}

static void ntfyTopicMustBeLongAndSimple() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.ntfyTopic = "waterleak";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyTopic),
                          static_cast<int>(applyInput(c, in)));
    in.ntfyTopic = "has spaces in the topic name";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadNtfyTopic),
                          static_cast<int>(applyInput(c, in)));
}

static void emptyOtaInputKeepsExistingPassword() {
    DeviceConfig c;
    std::strcpy(c.otaPassword, "existing-pass");
    ConfigInput in = valid();
    in.otaPassword = "";
    applyInput(c, in);
    TEST_ASSERT_EQUAL_STRING("existing-pass", c.otaPassword);
    in.otaPassword = "short";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadOtaPassword),
                          static_cast<int>(applyInput(c, in)));
}

static void emptyMqttPasswordKeepsStoredOne() {
    DeviceConfig c;
    applyInput(c, valid());
    ConfigInput in = valid();
    in.mqttPassword = "";
    applyInput(c, in);
    TEST_ASSERT_EQUAL_STRING("s3cret pass", c.mqttPassword);
    in.mqttPassword = "new-one";
    applyInput(c, in);
    TEST_ASSERT_EQUAL_STRING("new-one", c.mqttPassword);
}

static void valuesEchoedIntoHtmlRejectMarkupCharacters() {
    DeviceConfig c;
    for (const char* bad : {"a\"b", "a<b", "a'b", "a&b", "a\\b"}) {
        ConfigInput in = valid();
        in.mqttUser = bad;
        TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadMqttUser),
                              static_cast<int>(applyInput(c, in)));
    }
    ConfigInput in = valid();
    in.otaPassword = "abc\"defghijk";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::BadOtaPassword),
                          static_cast<int>(applyInput(c, in)));
}

static void passwordsMayContainSpecialCharacters() {
    DeviceConfig c;
    ConfigInput in = valid();
    in.mqttPassword = "p\"a<s>s&'\\";
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::None), static_cast<int>(applyInput(c, in)));
}

static void nullFieldsAreTreatedAsEmpty() {
    DeviceConfig c;
    const ConfigInput in{nullptr, nullptr,           nullptr, nullptr,
                         nullptr, "https://ntfy.sh", nullptr, nullptr};
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ConfigError::None), static_cast<int>(applyInput(c, in)));
    TEST_ASSERT_EQUAL_UINT16(1883, c.mqttPort);
}

static void tokensUseTheFullAlphabetAndTerminate() {
    FakeRandom rnd;
    rnd.values = {0, 31, 1, 32};  // 32 wraps to 0: modulo must keep it in range.
    char out[5];
    generateToken(rnd, out, sizeof out);
    TEST_ASSERT_EQUAL_CHAR('a', out[0]);
    TEST_ASSERT_EQUAL_CHAR('9', out[1]);
    TEST_ASSERT_EQUAL_CHAR('b', out[2]);
    TEST_ASSERT_EQUAL_CHAR('a', out[3]);
    TEST_ASSERT_EQUAL_CHAR('\0', out[4]);
}

static void firstBootGeneratesAllSecretsOnce() {
    FakeRandom rnd;
    DeviceConfig c;
    TEST_ASSERT_TRUE(ensureGeneratedSecrets(c, rnd));
    TEST_ASSERT_EQUAL_INT(16, static_cast<int>(std::strlen(c.otaPassword)));
    TEST_ASSERT_EQUAL_INT(10, static_cast<int>(std::strlen(c.apPassword)));
    TEST_ASSERT_EQUAL_INT(26, static_cast<int>(std::strlen(c.ntfyTopic)));
    TEST_ASSERT_TRUE(std::strlen(c.apPassword) >= 8);  // WPA2 minimum.
    const DeviceConfig before = c;
    TEST_ASSERT_FALSE(ensureGeneratedSecrets(c, rnd));
    TEST_ASSERT_EQUAL_STRING(before.ntfyTopic, c.ntfyTopic);
}

static void clearedTopicStaysClearedAfterFirstBoot() {
    FakeRandom rnd;
    DeviceConfig c;
    ensureGeneratedSecrets(c, rnd);
    c.ntfyTopic[0] = '\0';  // User switches ntfy off in the portal.
    TEST_ASSERT_FALSE(ensureGeneratedSecrets(c, rnd));
    TEST_ASSERT_EQUAL_STRING("", c.ntfyTopic);
}

static void emptyOtaPasswordIsRegenerated() {
    FakeRandom rnd;
    DeviceConfig c;
    ensureGeneratedSecrets(c, rnd);
    c.otaPassword[0] = '\0';
    TEST_ASSERT_TRUE(ensureGeneratedSecrets(c, rnd));
    TEST_ASSERT_EQUAL_INT(16, static_cast<int>(std::strlen(c.otaPassword)));
}

static void userChosenTopicSurvivesGeneration() {
    FakeRandom rnd;
    DeviceConfig c;
    ConfigInput in = valid();
    applyInput(c, in);
    ensureGeneratedSecrets(c, rnd);
    TEST_ASSERT_EQUAL_STRING("abcdefghijklmnop2345", c.ntfyTopic);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(acceptsAValidForm);
    RUN_TEST(tlsFlagIsParsed);
    RUN_TEST(emptyHostAndTopicDisableTheFeatures);
    RUN_TEST(rejectedFormLeavesConfigUntouched);
    RUN_TEST(rejectsBadHostPortAndText);
    RUN_TEST(rejectsOverlongValuesInsteadOfTruncating);
    RUN_TEST(ntfyServerMustBeHttps);
    RUN_TEST(ntfyTopicMustBeLongAndSimple);
    RUN_TEST(emptyOtaInputKeepsExistingPassword);
    RUN_TEST(emptyMqttPasswordKeepsStoredOne);
    RUN_TEST(valuesEchoedIntoHtmlRejectMarkupCharacters);
    RUN_TEST(passwordsMayContainSpecialCharacters);
    RUN_TEST(nullFieldsAreTreatedAsEmpty);
    RUN_TEST(tokensUseTheFullAlphabetAndTerminate);
    RUN_TEST(firstBootGeneratesAllSecretsOnce);
    RUN_TEST(clearedTopicStaysClearedAfterFirstBoot);
    RUN_TEST(emptyOtaPasswordIsRegenerated);
    RUN_TEST(userChosenTopicSurvivesGeneration);
    return UNITY_END();
}
