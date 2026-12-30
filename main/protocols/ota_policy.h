#pragma once

#include <string>

struct CheckVersionUrlInput {
    std::string nvs_ota_url;
    std::string config_ota_url;
    bool overseas;
};

struct BootProtocolInput {
    bool ota_has_mqtt;
    bool ota_has_websocket;
    std::string nvs_websocket_url;
    std::string config_websocket_url;
};

enum class BootProtocol {
    kMqtt,
    kWebsocket,
};

std::string ResolveCheckVersionUrl(const CheckVersionUrlInput& input);
BootProtocol ChooseBootProtocol(const BootProtocolInput& input);
bool ActivationChallengeErasesNvs(const std::string& check_version_url);
inline bool OtaCheckBlocksProtocol(bool check_ok, bool has_bridge_websocket_url) {
    return !check_ok && !has_bridge_websocket_url;
}
inline bool OtaRetryMayAlert(bool silent_retry, bool turn_active) {
    return !silent_retry && !turn_active;
}
inline bool DeviceTurnActive(int device_state, int connecting, int listening, int speaking) {
    return device_state == connecting || device_state == listening || device_state == speaking;
}
inline bool OtaUpgradeMayStart(bool silent_retry, bool turn_active) {
    return !silent_retry || !turn_active;
}
inline bool OtaObjectMayRelease(bool activation_done, bool retry_running) {
    return activation_done && !retry_running;
}
