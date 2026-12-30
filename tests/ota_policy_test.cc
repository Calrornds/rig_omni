#include "ota_policy.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

const char* kOverseas = "https://xl-api.luwudynamics.ai/xiaolu/ota/";
const char* kDomestic = "https://xl-api.xgorobot.com/xiaolu/ota/";
const char* kBridge = "https://bridge.example/xiaolu/ota/";

}  // namespace

int main() {
    Expect(ResolveCheckVersionUrl({"https://nvs.example/ota/", "https://config.example/ota/", true}) ==
               "https://nvs.example/ota/",
           "NVS wifi.ota_url wins over CONFIG_OTA_URL and region");
    Expect(ResolveCheckVersionUrl({"", "https://config.example/ota/", false}) == "https://config.example/ota/",
           "empty NVS uses CONFIG_OTA_URL");
    Expect(ResolveCheckVersionUrl({"", "", true}) == kOverseas,
           "no overrides overseas uses the official Luwu URL");
    Expect(ResolveCheckVersionUrl({"", "", false}) == kDomestic,
           "no overrides domestic uses the official Luwu URL");

    Expect(ChooseBootProtocol({true, true, "wss://nvs.example/ws", "wss://config.example/ws"}) == BootProtocol::kMqtt,
           "OTA mqtt wins over a websocket object and stored URLs");
    Expect(ChooseBootProtocol({false, true, "", ""}) == BootProtocol::kWebsocket,
           "OTA websocket object selects WebSocket when mqtt is absent");
    Expect(ChooseBootProtocol({false, false, "wss://nvs.example/ws", ""}) == BootProtocol::kWebsocket,
           "NVS websocket.url selects WebSocket without an OTA websocket object");
    Expect(ChooseBootProtocol({false, false, "", "wss://config.example/ws"}) == BootProtocol::kWebsocket,
           "CONFIG_WEBSOCKET_URL selects WebSocket without an OTA websocket object");
    Expect(ChooseBootProtocol({false, false, "", ""}) == BootProtocol::kMqtt,
           "no overrides and no websocket object stay on MQTT");

    Expect(ActivationChallengeErasesNvs(kOverseas), "official overseas challenge erases NVS");
    Expect(ActivationChallengeErasesNvs(kDomestic), "official domestic challenge erases NVS");
    Expect(ActivationChallengeErasesNvs("HTTPS://XL-API.LUWUDYNAMICS.AI:443/xiaolu/ota/"),
           "Luwu host with scheme case and port still erases NVS");
    Expect(ActivationChallengeErasesNvs("https://user:pass@xl-api.xgorobot.com/xiaolu/ota/?e=1"),
           "Luwu host with userinfo and query still erases NVS");
    Expect(ActivationChallengeErasesNvs("http://xl-api.luwudynamics.ai"),
           "Luwu host without a path still erases NVS");
    Expect(!ActivationChallengeErasesNvs(kBridge), "a non-Luwu host does not erase NVS");
    Expect(!ActivationChallengeErasesNvs("https://ota.xl-api.luwudynamics.ai/xiaolu/ota/"),
           "a subdomain of a Luwu host does not erase NVS");
    Expect(!ActivationChallengeErasesNvs("https://xl-api.luwudynamics.ai.evil.com/xiaolu/ota/"),
           "a lookalike host does not erase NVS");
    Expect(!ActivationChallengeErasesNvs("https://not-xl-api.xgorobot.com/xiaolu/ota/"),
           "a different host on the Luwu domain does not erase NVS");
    Expect(!ActivationChallengeErasesNvs(""), "an empty check URL does not erase NVS");

    Expect(!OtaCheckBlocksProtocol(false, true),
           "a stored websocket url lets protocol start after an OTA failure");
    Expect(OtaCheckBlocksProtocol(false, false),
           "without a stored websocket url an OTA failure still blocks");
    Expect(!OtaCheckBlocksProtocol(true, false), "a successful OTA check does not block");
    Expect(!OtaCheckBlocksProtocol(false, true),
           "a later OTA failure with a stored websocket url still does not block");
    Expect(!OtaRetryMayAlert(true, false), "a silent OTA retry does not alert");
    Expect(!OtaRetryMayAlert(false, true), "an OTA retry does not alert during a turn");
    Expect(OtaRetryMayAlert(false, false), "a foreground OTA retry may alert when idle");
    Expect(DeviceTurnActive(2, 1, 2, 3), "listening is a turn");
    Expect(!DeviceTurnActive(0, 1, 2, 3), "idle is not a turn");
    Expect(!OtaUpgradeMayStart(true, true),
           "a silent OTA retry does not start an update during a turn");
    Expect(OtaUpgradeMayStart(true, false),
           "a silent OTA retry may start an update when idle");
    Expect(OtaUpgradeMayStart(false, true),
           "a foreground OTA check may still start an update");
    Expect(!OtaObjectMayRelease(false, false),
           "ota_ stays alive until activation has finished");
    Expect(!OtaObjectMayRelease(true, true),
           "ota_ stays alive while the silent retry is running");
    Expect(OtaObjectMayRelease(true, false),
           "ota_ is released after activation and the silent retry");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "ota_policy_test passed\n";
    return 0;
}
