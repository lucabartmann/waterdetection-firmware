#include "app/device_config.h"

#include <cstdlib>
#include <cstring>

namespace wd {

namespace {

// Exactly 32 symbols (no 0/o, 1/l look-alikes) so that `% 32` on a 32 bit value is unbiased.
constexpr char kTokenAlphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";
static_assert(sizeof(kTokenAlphabet) - 1 == 32, "token alphabet must have exactly 32 symbols");

bool isHostChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
           c == '-';
}

bool isTopicChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-';
}

// Printable ASCII only. Keeps control characters and anything that could break a log line or a
// JSON string out of stored values.
bool isPrintable(char c) {
    return c >= 0x20 && c <= 0x7e;
}

// Values that the portal echoes back into HTML attributes (and that end up in JSON/URLs) must not
// contain characters that could break out of them. Passwords are never echoed, so they may.
bool isSafeText(char c) {
    return isPrintable(c) && c != '"' && c != '\'' && c != '<' && c != '>' && c != '&' && c != '\\';
}

template <typename Pred>
bool allMatch(const char* s, Pred pred) {
    for (; *s != '\0'; ++s) {
        if (!pred(*s)) {
            return false;
        }
    }
    return true;
}

bool fits(const char* s, size_t capacity, size_t minLength = 0) {
    const size_t n = std::strlen(s);
    return n >= minLength && n < capacity;
}

bool startsWith(const char* s, const char* prefix) {
    return std::strncmp(s, prefix, std::strlen(prefix)) == 0;
}

}  // namespace

ConfigError applyInput(DeviceConfig& config, const ConfigInput& in) {
    const char* host = in.mqttHost != nullptr ? in.mqttHost : "";
    const char* user = in.mqttUser != nullptr ? in.mqttUser : "";
    const char* pass = in.mqttPassword != nullptr ? in.mqttPassword : "";
    const char* server = in.ntfyServer != nullptr ? in.ntfyServer : "";
    const char* topic = in.ntfyTopic != nullptr ? in.ntfyTopic : "";
    const char* ota = in.otaPassword != nullptr ? in.otaPassword : "";
    const char* portText = in.mqttPort != nullptr ? in.mqttPort : "";
    const char* tlsText = in.mqttTls != nullptr ? in.mqttTls : "";

    if (!fits(host, sizeof config.mqttHost) || !allMatch(host, isHostChar)) {
        return ConfigError::BadMqttHost;
    }
    long port = 1883;
    if (*portText != '\0') {
        char* end = nullptr;
        port = std::strtol(portText, &end, 10);
        if (*end != '\0' || port < 1 || port > 65535) {
            return ConfigError::BadMqttPort;
        }
    }
    if (!fits(user, sizeof config.mqttUser) || !allMatch(user, isSafeText)) {
        return ConfigError::BadMqttUser;
    }
    if (!fits(pass, sizeof config.mqttPassword) || !allMatch(pass, isPrintable)) {
        return ConfigError::BadMqttPassword;
    }
    // Plain http would send alerts and the topic in clear text; refuse it outright.
    if (!fits(server, sizeof config.ntfyServer, 9) || !startsWith(server, "https://") ||
        !allMatch(server, isSafeText)) {
        return ConfigError::BadNtfyServer;
    }
    // The topic is the only secret on ntfy.sh: refuse short, guessable ones.
    if (*topic != '\0' &&
        (!fits(topic, sizeof config.ntfyTopic, 16) || !allMatch(topic, isTopicChar))) {
        return ConfigError::BadNtfyTopic;
    }
    if (*ota != '\0' && (!fits(ota, sizeof config.otaPassword, 8) || !allMatch(ota, isSafeText))) {
        return ConfigError::BadOtaPassword;
    }

    std::strcpy(config.mqttHost, host);
    config.mqttPort = static_cast<uint16_t>(port);
    config.mqttTls = *tlsText == '1' || *tlsText == 'y' || *tlsText == 'Y' || *tlsText == 't';
    std::strcpy(config.mqttUser, user);
    if (*pass != '\0') {
        std::strcpy(config.mqttPassword, pass);  // Empty input keeps the stored password.
    }
    std::strcpy(config.ntfyServer, server);
    std::strcpy(config.ntfyTopic, topic);
    if (*ota != '\0') {
        std::strcpy(config.otaPassword, ota);  // Empty input keeps the generated one.
    }
    return ConfigError::None;
}

void generateToken(IRandom& random, char* out, size_t length) {
    for (size_t i = 0; i + 1 < length; ++i) {
        out[i] = kTokenAlphabet[random.next() % 32];
    }
    if (length > 0) {
        out[length - 1] = '\0';
    }
}

bool ensureGeneratedSecrets(DeviceConfig& config, IRandom& random) {
    bool changed = false;
    if (config.otaPassword[0] == '\0') {
        generateToken(random, config.otaPassword, 17);  // 16 chars = 80 bits
        changed = true;
    }
    if (config.apPassword[0] == '\0') {
        // Typed by a human from a sticker, so short; WPA2 minimum is 8.
        generateToken(random, config.apPassword, 11);  // 10 chars = 50 bits
        changed = true;
    }
    if (!config.secretsGenerated) {
        if (config.ntfyTopic[0] == '\0') {
            generateToken(random, config.ntfyTopic, 27);  // 26 chars = 130 bits
        }
        config.secretsGenerated = true;
        changed = true;
    }
    return changed;
}

const char* toString(ConfigError error) {
    switch (error) {
        case ConfigError::None:
            return "ok";
        case ConfigError::BadMqttHost:
            return "MQTT host: letters, digits, '.' and '-' only";
        case ConfigError::BadMqttPort:
            return "MQTT port must be 1-65535";
        case ConfigError::BadMqttUser:
            return "MQTT user: printable ASCII, max 31";
        case ConfigError::BadMqttPassword:
            return "MQTT password: printable ASCII, max 63";
        case ConfigError::BadNtfyServer:
            return "ntfy server must start with https://";
        case ConfigError::BadNtfyTopic:
            return "ntfy topic: 16-47 chars of letters, digits, '_' or '-'";
        case ConfigError::BadOtaPassword:
            return "OTA password: 8-23 printable ASCII chars";
    }
    return "?";
}

}  // namespace wd
