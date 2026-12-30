#include "../main/display/speaker_palette.h"
#include "../main/protocols/ota_policy.h"

#include <fstream>
#include <iostream>
#include <sstream>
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

std::string ReadFile(const char* path) {
    std::ifstream in(path);
    if (!in) {
        return {};
    }
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string ReadRepoFile(const char* relative) {
    std::string direct = ReadFile(relative);
    if (!direct.empty()) {
        return direct;
    }
    return ReadFile((std::string("../") + relative).c_str());
}

std::string SliceBetween(const std::string& text, const char* start, const char* end) {
    auto from = text.find(start);
    if (from == std::string::npos) {
        return {};
    }
    auto to = text.find(end, from);
    if (to == std::string::npos) {
        return text.substr(from);
    }
    return text.substr(from, to - from);
}

int CountNeedle(const std::string& text, const char* needle) {
    int count = 0;
    for (size_t pos = 0; (pos = text.find(needle, pos)) != std::string::npos; pos += 1) {
        count++;
    }
    return count;
}

}  // namespace

int main() {
    std::cout << std::unitbuf;

    Expect(!OtaCheckBlocksProtocol(false, true),
           "a stored websocket url lets protocol start after the first OTA failure");
    Expect(OtaCheckBlocksProtocol(false, false),
           "without a stored websocket url the OTA check still retries");
    Expect(!OtaCheckBlocksProtocol(true, true), "a successful OTA check does not block protocol");
    Expect(!OtaCheckBlocksProtocol(true, false),
           "a successful OTA check does not block protocol without a stored url");

    SpeakerFace chief{};
    SpeakerFace junior{};
    SpeakerFace bot{};
    Expect(ParseSpeakerMessage("chief", nullptr, &chief), "chief face parses");
    Expect(ParseSpeakerMessage("linxis-jr", nullptr, &junior), "linxis-jr face parses");
    Expect(ParseSpeakerMessage("bot", "#112233", &bot), "bot face parses");
    Expect(std::strcmp(EmotionForSpeaker(chief, "sleepy"), "sleepy") == 0, "chief shows sleepy");
    Expect(std::strcmp(EmotionForSpeaker(junior, "sleepy"), "sleepy") == 0, "linxis-jr shows sleepy");
    Expect(std::strcmp(EmotionForSpeaker(bot, "sleepy"), "sleepy") == 0, "bot shows sleepy");
    Expect(std::strcmp(EmotionForSpeaker(chief, "happy"), "happy") == 0, "chief shows happy");
    Expect(std::strcmp(EmotionForSpeaker(junior, "sad"), "sad") == 0, "linxis-jr shows sad");
    Expect(std::strcmp(EmotionForSpeaker(bot, "cool"), "cool") == 0, "bot shows cool");

    const std::string application = ReadRepoFile("main/application.cc");
    const std::string robot = ReadRepoFile("main/boards/puppy/robot.cc");
    const std::string robot_h = ReadRepoFile("main/boards/puppy/robot.h");
    const std::string puppy_board = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string blufi = ReadRepoFile("main/boards/common/blufi.cpp");
    const std::string afsk = ReadRepoFile("main/boards/common/afsk_demod.cc");
    const std::string wifi_board = ReadRepoFile("main/boards/common/wifi_board.cc");
    const std::string lang = ReadRepoFile("main/lang_runtime.cc");
    const std::string cmake = ReadRepoFile("main/CMakeLists.txt");
    const std::string es_json = ReadRepoFile("main/assets/locales/es/language.json");
    const std::string partitions = ReadRepoFile("partitions/16m.csv");
    Expect(!application.empty() && !robot.empty() && !puppy_board.empty() && !blufi.empty() &&
               !afsk.empty() && !wifi_board.empty() && !lang.empty(),
           "audit sources are readable");

    const std::string check = SliceBetween(application, "void Application::CheckNewVersion()",
                                           "void Application::InitializeProtocol()");
    Expect(!check.empty(), "CheckNewVersion is present");
    Expect(check.find("OtaCheckBlocksProtocol") != std::string::npos,
           "CheckNewVersion asks whether an OTA failure still blocks protocol");
    Expect(check.find("ota_defer_allowed_") != std::string::npos,
           "CheckNewVersion defers the OTA retry only on the first failure");
    Expect(check.find("websocket") != std::string::npos, "CheckNewVersion reads the stored websocket url");

    const std::string wake = SliceBetween(application, "void Application::HandleWakeWordDetectedEvent()",
                                          "void Application::ContinueWakeWordInvoke(");
    Expect(!wake.empty(), "HandleWakeWordDetectedEvent is present");
    const std::string idle_hold = SliceBetween(wake, "IdleOpenHoldsChannel", "auto state");
    Expect(idle_hold.find("EnableWakeWordDetection(true)") != std::string::npos,
           "a wake word during idle open turns detection back on");
    const std::string finish = SliceBetween(application, "static void Finish(Application* self, bool opened, PublishedIdleChannel published)",
                                            "static void End()");
    Expect(!finish.empty(), "idle open Finish is present");
    Expect(finish.find("EnableWakeWordDetection(true)") != std::string::npos,
           "idle open Finish turns wake word detection back on");

    Expect(blufi.find("Recv STA PASSWORD : %s") == std::string::npos,
           "BluFi log does not print the Wi-Fi password");
    Expect(blufi.find("Recv STA PASSWORD") != std::string::npos, "BluFi still logs that a password arrived");
    Expect(afsk.find("Password: %s") == std::string::npos, "acoustic log does not print the Wi-Fi password");
    Expect(afsk.find("password received") != std::string::npos ||
               afsk.find("Password received") != std::string::npos,
           "acoustic path still logs that a password arrived");

    Expect(wifi_board.find("IsInitialized()") != std::string::npos,
           "Wi-Fi config mode checks that the network manager is initialized");
    const std::string enter = SliceBetween(wifi_board, "void WifiBoard::EnterWifiConfigMode()",
                                           "bool WifiBoard::IsInWifiConfigMode()");
    Expect(enter.find("IsInitialized()") != std::string::npos,
           "EnterWifiConfigMode refuses to start before StartNetwork");
    Expect(CountNeedle(blufi, "esp_netif_create_default_wifi_sta()") <= 1,
           "BluFi creates the STA netif in one helper");
    Expect(blufi.find("EnsureStaNetif") != std::string::npos, "BluFi uses one STA create helper");

    const std::string leave_triple = SliceBetween(robot, "Triple click: Exit calibration mode",
                                                  "click_count = 0");
    Expect(!leave_triple.empty(), "triple click exit path is present");
    Expect(leave_triple.find("gpio_get_level") != std::string::npos,
           "leaving calibration waits for the button release");
    Expect(robot.find("ApplyDisplayEmotion") != std::string::npos,
           "robot paints through the unique wake path");

    const std::string check_cal = SliceBetween(puppy_board, "void CheckCalibration(",
                                               "bool GetBatteryLevel(");
    Expect(!check_cal.empty(), "CheckCalibration is present");
    Expect(check_cal.find("ApplyDisplayEmotion") != std::string::npos,
           "CheckCalibration paints through the unique wake path");
    Expect(check_cal.find("display->SetEmotion(\"neutral\")") == std::string::npos,
           "CheckCalibration does not paint neutral with a direct SetEmotion");

    const std::string set_cal = SliceBetween(puppy_board, "void Calibrate(",
                                             "void ControlLaser(");
    Expect(set_cal.find("ApplyDisplayEmotion") != std::string::npos,
           "Calibrate paints through the unique wake path");

    const std::string release = SliceBetween(puppy_board, "void ReleaseWakeForEmotion()",
                                             "void InitializeCamera()");
    Expect(release.find("wake_apply_mu_") != std::string::npos,
           "ReleaseWakeForEmotion reads wake state under the apply lock");

    const std::string sync = SliceBetween(puppy_board, "void SyncPantallitaDisplayLocked()",
                                          "void StartPantallitaRuntime()");
    Expect(sync.find("HideCanvas()") != std::string::npos, "closing the canvas still hides it");
    Expect(sync.find("ApplyDisplayEmotion") != std::string::npos ||
               sync.find("SetEmotion") != std::string::npos,
           "closing the canvas restores the face");

    Expect(lang.find("Code::en_US))") == std::string::npos,
           "saved language is not capped at en-US");
    Expect(lang.find("Code::es") != std::string::npos, "Puppy default language is Spanish");
    Expect(lang.find("CONFIG_BOARD_TYPE_PUPPY") != std::string::npos,
           "Spanish default is Puppy only");
    Expect(!es_json.empty() && es_json.find("\"type\": \"es\"") != std::string::npos,
           "Spanish language.json exists");
    Expect(cmake.find("locales/es/") != std::string::npos, "CMake embeds Spanish locale sounds");

    Expect(robot.find("nvs") != std::string::npos || robot.find("Settings") != std::string::npos,
           "calibration is stored in NVS");
    Expect(robot.find("FLASH_ZERO_POS_ADDR") != std::string::npos ||
               robot_h.find("FLASH_ZERO_POS_ADDR") != std::string::npos,
           "legacy flash calibration is still readable once");
    Expect(partitions.find("assets") != std::string::npos && partitions.find("0x800000") != std::string::npos,
           "partition table stays unchanged");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "puppy_audit_test passed\n";
    return 0;
}
