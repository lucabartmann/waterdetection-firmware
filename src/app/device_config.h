#pragma once

#include <cstddef>
#include <cstdint>

#include "ports/ports.h"

namespace wd {

// Runtime configuration entered in the setup portal or generated on first boot. Fixed buffers on
// purpose: no heap, and the sizes double as the validation limits.
struct DeviceConfig {
    char mqttHost[64]{};  // Empty disables MQTT.
    uint16_t mqttPort{1883};
    bool mqttTls{false};
    char mqttUser[32]{};
    char mqttPassword[64]{};
    char ntfyServer[64]{"https://ntfy.sh"};
    char ntfyTopic[48]{};  // Empty disables ntfy. Doubles as the only secret on ntfy.sh.
    char otaPassword[24]{};
    char apPassword[16]{};  // WPA2 password of the setup hotspot.
    // True once first-boot secrets exist. Lets the user clear the ntfy topic to switch ntfy off
    // without it being regenerated on the next start.
    bool secretsGenerated{false};
};

enum class ConfigError : uint8_t {
    None,
    BadMqttHost,
    BadMqttPort,
    BadMqttUser,
    BadMqttPassword,
    BadNtfyServer,
    BadNtfyTopic,
    BadOtaPassword
};

// Raw text as it arrives from the portal. Nothing in here is trusted.
struct ConfigInput {
    const char* mqttHost;
    const char* mqttPort;
    const char* mqttTls;
    const char* mqttUser;
    const char* mqttPassword;  // Empty keeps the stored one: the portal never echoes it back.
    const char* ntfyServer;
    const char* ntfyTopic;
    const char* otaPassword;
};

// Validates every field first and only then writes: a rejected form leaves `config` untouched.
ConfigError applyInput(DeviceConfig& config, const ConfigInput& input);

// Fills in anything missing (topic, OTA password, hotspot password) from the RNG. Returns true if
// something changed and the config must be saved.
bool ensureGeneratedSecrets(DeviceConfig& config, IRandom& random);

// Random token from an alphabet without look-alike characters (no 0/o, 1/l). 5 bits per char,
// so 26 characters carry 130 bits.
void generateToken(IRandom& random, char* out, size_t length);

const char* toString(ConfigError error);

}  // namespace wd
