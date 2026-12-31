#ifndef CONFIG_BOARD_TYPE_PUPPY
#define CONFIG_BOARD_TYPE_PUPPY 1
#endif

#include "../main/boards/puppy/boot_calibration.h"
#include "../main/boards/puppy/factory_store.h"
#include "../main/boards/puppy/zero_pos_store.h"
#include "../main/settings.h"
#include "display.h"
#include "esp_flash.h"
#include "factory_host/nvs_host.h"
#include "motor.h"
#include "nvs_flash.h"
#include "robot.h"

#include <cstdint>
#include <cstring>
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
    std::string nested = std::string("../") + relative;
    return ReadFile(nested.c_str());
}

std::string CalBlob(const uint32_t* data) {
    return std::string(reinterpret_cast<const char*>(data), sizeof(uint32_t) * kZeroPosCount);
}

bool BlobValid(const std::string& blob, uint32_t* data) {
    if (blob.size() != sizeof(uint32_t) * kZeroPosCount) {
        return false;
    }
    std::memcpy(data, blob.data(), blob.size());
    return ZeroPosBlockValid(data, kZeroPosCount);
}

void SetMotorFeedback(const uint32_t* data) {
    for (size_t i = 0; i < kZeroPosCount; i++) {
        motor[i].FbPos = static_cast<short>(data[i]);
        motor[i].ZeroPos = 0;
    }
}

bool MotorsMatch(const uint32_t* data) {
    for (size_t i = 0; i < kZeroPosCount; i++) {
        if (static_cast<uint32_t>(motor[i].ZeroPos) != data[i]) {
            return false;
        }
    }
    return true;
}

bool HostFlashMatches(const uint32_t* data) {
    uint32_t flash_data[kZeroPosCount] = {0};
    if (esp_flash_read(nullptr, flash_data, kZeroPosFlashAddr, sizeof(flash_data)) != ESP_OK) {
        return false;
    }
    return ZeroPosBlocksEqual(flash_data, data, kZeroPosCount);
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

bool PartitionLineHas(const std::string& csv, const char* name, const char* offset,
                      const char* size) {
    std::istringstream in(csv);
    std::string line;
    while (std::getline(in, line)) {
        if (line.find(name) == 0 && line.find(offset) != std::string::npos &&
            line.find(size) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void SeedCurrentRobot() {
    HostNvsPutStr("nvs", "websocket", "url", "wss://bridge.example/ws");
    HostNvsPutStr("nvs", "websocket", "cf_id", "id-placeholder");
    HostNvsPutStr("nvs", "websocket", "cf_secret", "secret-placeholder");
    HostNvsPutStr("nvs", "wifi", "ota_url", "https://bridge.example/xiaolu/ota/");
    HostNvsPutStr("nvs", "wifi", "ssid", "lab-ssid");
    const uint32_t cal[kZeroPosCount] = {2400, 600, 2400, 600, 1500};
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(cal));
}

}  // namespace

int main() {
    Expect(FactoryKeyIsProtected("websocket", "url"), "websocket url is a factory key");
    Expect(FactoryKeyIsProtected("websocket", "cf_id"), "websocket cf_id is a factory key");
    Expect(FactoryKeyIsProtected("websocket", "cf_secret"), "websocket cf_secret is a factory key");
    Expect(FactoryKeyIsProtected("wifi", "ota_url"), "wifi ota_url is a factory key");
    Expect(FactoryKeyIsProtected("cal", "zero"), "cal zero is a factory key");
    Expect(!FactoryKeyIsProtected("websocket", "token"), "websocket token stays on the current nvs");
    Expect(!FactoryKeyIsProtected("wifi", "ssid"), "wifi ssid stays on the current nvs");
    Expect(FactoryNamespaceUsesFactory("websocket"), "websocket opens nvs_fab");
    Expect(FactoryNamespaceUsesFactory("cal"), "cal opens nvs_fab");
    Expect(FactoryNamespaceUsesFactory("wifi"), "wifi opens nvs_fab for ota_url");
    Expect(!FactoryNamespaceUsesFactory("display"), "display does not open nvs_fab");

    Expect(FactoryOtaMayWriteBridgeKeys(true, true, true, false, false),
           "matching factory ota host may write bridge keys");
    Expect(!FactoryOtaMayWriteBridgeKeys(true, true, false, true, false),
           "a foreign ota host may not write factory bridge keys");
    Expect(FactoryOtaMayWriteBridgeKeys(true, false, false, true, false),
           "with no factory ota_url the effective ota host may write bridge keys");
    Expect(!FactoryOtaMayWriteBridgeKeys(true, false, false, true, true),
           "with no factory ota_url the default check server may not write bridge keys");
    Expect(!FactoryOtaMayWriteBridgeKeys(true, false, false, false, false),
           "with no factory ota_url a foreign host may not write bridge keys");
    Expect(!FactoryOtaMayWriteBridgeKeys(true, true, true, true, true),
           "the default check server never writes cf keys");
    Expect(FactoryMaySendAccessSecret(true, true, true),
           "matching factory websocket host may send access secrets");
    Expect(!FactoryMaySendAccessSecret(true, true, false),
           "a foreign websocket host may not receive access secrets");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    Expect(FactoryStoreReady(), "factory store init succeeds when nvs_fab is present");
    Expect(HostNvsGetStr("nvs_fab", "websocket", "url") == "wss://bridge.example/ws",
           "first boot copies websocket url into nvs_fab");
    Expect(HostNvsGetStr("nvs_fab", "websocket", "cf_id") == "id-placeholder",
           "first boot copies cf_id into nvs_fab");
    Expect(HostNvsGetStr("nvs_fab", "websocket", "cf_secret") == "secret-placeholder",
           "first boot copies cf_secret into nvs_fab");
    Expect(HostNvsGetStr("nvs_fab", "wifi", "ota_url") == "https://bridge.example/xiaolu/ota/",
           "first boot copies ota_url into nvs_fab");
    Expect(HostNvsHas("nvs_fab", "cal", "zero"), "first boot copies nvs calibration into nvs_fab");
    Expect(HostNvsMigrated(), "first boot marks migration done in nvs_fab");
    Expect(HostNvsGetStr("nvs", "websocket", "url") == "wss://bridge.example/ws",
           "migration leaves the current nvs url in place");

    {
        Settings websocket("websocket", false);
        Settings wifi("wifi", false);
        Settings cal("cal", false);
        Expect(websocket.GetString("url") == "wss://bridge.example/ws",
               "Settings reads the factory websocket url");
        Expect(wifi.GetString("ota_url") == "https://bridge.example/xiaolu/ota/",
               "Settings reads the factory ota_url");
        Expect(wifi.GetString("ssid") == "lab-ssid", "Settings still reads wifi ssid from current nvs");
        std::string blob;
        Expect(cal.GetBlob("zero", &blob) && blob.size() == 20, "Settings reads factory calibration");
    }

    nvs_flash_erase();
    {
        Settings websocket("websocket", false);
        Settings wifi("wifi", false);
        Settings cal("cal", false);
        Expect(websocket.GetString("url") == "wss://bridge.example/ws",
               "after a full nvs erase the factory url is still read");
        Expect(websocket.GetString("cf_id") == "id-placeholder",
               "after a full nvs erase the factory cf_id is still read");
        Expect(websocket.GetString("cf_secret") == "secret-placeholder",
               "after a full nvs erase the factory cf_secret is still read");
        Expect(wifi.GetString("ota_url") == "https://bridge.example/xiaolu/ota/",
               "after a full nvs erase the factory ota_url is still read");
        std::string blob;
        Expect(cal.GetBlob("zero", &blob) && blob.size() == 20,
               "after a full nvs erase the factory calibration is still read");
        Expect(wifi.GetString("ssid").empty(), "after a full nvs erase wifi credentials are gone");
    }

    HostNvsPutStr("nvs", "websocket", "url", "wss://old.example/ws");
    HostNvsPutStr("nvs", "wifi", "ota_url", "https://old.example/xiaolu/ota/");
    const uint32_t old_cal[5] = {2100, 700, 2200, 800, 1600};
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(old_cal));
    FactoryStoreInit();
    {
        Settings websocket("websocket", false);
        Settings wifi("wifi", false);
        Settings cal("cal", false);
        Expect(websocket.GetString("url") == "wss://bridge.example/ws",
               "after migration and reset an old nvs url does not replace nvs_fab");
        Expect(wifi.GetString("ota_url") == "https://bridge.example/xiaolu/ota/",
               "after migration and reset an old ota_url does not replace nvs_fab");
        std::string blob;
        const uint32_t kept_cal[5] = {2400, 600, 2400, 600, 1500};
        Expect(cal.GetBlob("zero", &blob) && blob == CalBlob(kept_cal),
               "after migration and reset an old calibration does not replace nvs_fab");
    }

    {
        Settings websocket("websocket", true);
        Settings wifi("wifi", true);
        Settings cal("cal", true);
        websocket.SetString("url", "wss://new.example/ws");
        wifi.SetString("ota_url", "https://new.example/xiaolu/ota/");
        const uint32_t next_cal[5] = {2300, 650, 2300, 650, 1550};
        Expect(cal.SetBlob("zero", CalBlob(next_cal)), "a new calibration write succeeds");
    }
    {
        Settings websocket("websocket", false);
        Settings wifi("wifi", false);
        Settings cal("cal", false);
        Expect(websocket.GetString("url") == "wss://new.example/ws",
               "a new url written after migration replaces nvs_fab");
        Expect(wifi.GetString("ota_url") == "https://new.example/xiaolu/ota/",
               "a new ota_url written after migration replaces nvs_fab");
        std::string blob;
        const uint32_t written_cal[5] = {2300, 650, 2300, 650, 1550};
        Expect(cal.GetBlob("zero", &blob) && blob == CalBlob(written_cal),
               "a new calibration written after migration replaces nvs_fab");
        Expect(HostNvsGetBlob("nvs", "cal", "zero") == CalBlob(written_cal),
               "a new calibration written after migration also replaces the current nvs");
        Expect(HostNvsGetStr("nvs_fab", "websocket", "url") == "wss://new.example/ws",
               "the new url landed in nvs_fab");
        Expect(!HostNvsHas("nvs", "websocket", "url") ||
                   HostNvsGetStr("nvs", "websocket", "url") != "wss://new.example/ws",
               "the new url write does not land on the current nvs");
    }

    HostNvsReset();
    const uint32_t flash_cal[kZeroPosCount] = {2400, 600, 2400, 600, 1500};
    HostFlashSetCal(flash_cal, kZeroPosCount);
    FactoryStoreInit();
    Expect(HostNvsGetBlob("nvs_fab", "cal", "zero") == CalBlob(flash_cal),
           "first boot copies a valid 0xFFF000 calibration when nvs has none");

    HostNvsReset();
    HostNvsSetPartitionPresent(false);
    HostNvsPutStr("nvs", "websocket", "url", "wss://bridge.example/ws");
    FactoryStoreInit();
    Expect(!FactoryStoreReady(), "missing nvs_fab leaves the factory store unread");
    {
        Settings websocket("websocket", true);
        websocket.SetString("url", "wss://next.example/ws");
    }
    {
        Settings websocket("websocket", false);
        Expect(websocket.GetString("url") == "wss://next.example/ws",
               "without nvs_fab reads and writes use the current nvs");
    }
    Expect(!HostNvsHas("nvs_fab", "websocket", "url"), "without nvs_fab nothing is written to factory");

    HostNvsReset();
    HostNvsSetPartitionPresent(false);
    const uint32_t nvs_cal[kZeroPosCount] = {2400, 600, 2400, 600, 1500};
    const uint32_t flash_only[kZeroPosCount] = {2100, 700, 2200, 800, 1600};
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(nvs_cal));
    HostFlashSetCal(flash_only, kZeroPosCount);
    FactoryStoreInit();
    Expect(ReadZeroPos() && MotorsMatch(nvs_cal),
           "without nvs_fab the real read order prefers nvs over flash");
    HostNvsEraseDefault();
    HostFlashSetCal(flash_only, kZeroPosCount);
    Expect(ReadZeroPos() && MotorsMatch(flash_only),
           "without nvs_fab flash is used after the current nvs calibration is gone");

    HostNvsReset();
    SeedCurrentRobot();
    HostFlashSetCal(flash_only, kZeroPosCount);
    FactoryStoreInit();
    Expect(ReadZeroPos() && MotorsMatch(flash_cal),
           "with nvs_fab the real read order prefers the factory blob");
    HostNvsPutBlob("nvs_fab", "cal", "zero", "bad");
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(nvs_cal));
    HostFlashSetCal(flash_only, kZeroPosCount);
    Expect(ReadZeroPos() && MotorsMatch(flash_only),
           "with nvs_fab an invalid factory blob falls through to flash, not leftover nvs");

    HostNvsReset();
    HostNvsSetInitFails(true);
    HostNvsPutStr("nvs", "websocket", "url", "wss://bridge.example/ws");
    FactoryStoreInit();
    Expect(!FactoryStoreReady(), "nvs_fab init failure leaves the factory store unread");
    {
        Settings websocket("websocket", false);
        Expect(websocket.GetString("url") == "wss://bridge.example/ws",
               "after init failure Settings still reads the current nvs");
    }

    HostNvsReset();
    SeedCurrentRobot();
    HostNvsSetStrFailOnCall(2);
    FactoryStoreInit();
    Expect(FactoryStoreReady(), "factory store stays ready after a partial copy failure");
    Expect(!HostNvsMigrated(), "a partial copy failure does not mark migration done");
    Expect(HostNvsGetStr("nvs_fab", "websocket", "url") == "wss://bridge.example/ws",
           "the first factory key can land before an intermediate copy fails");
    Expect(!HostNvsHas("nvs_fab", "websocket", "cf_id"),
           "an intermediate factory key stays missing after that copy fails");
    HostNvsSetStrFailOnCall(0);
    FactoryStoreInit();
    Expect(HostNvsMigrated(), "the next boot retries migration after a partial copy failure");
    Expect(HostNvsGetStr("nvs_fab", "websocket", "cf_id") == "id-placeholder",
           "the retry copies the intermediate cf_id");

    HostNvsReset();
    SeedCurrentRobot();
    HostNvsSetCommitFails(true);
    FactoryStoreInit();
    Expect(FactoryStoreReady(), "factory store stays ready after a commit failure");
    Expect(!HostNvsMigrated(), "a commit failure does not mark migration done");
    HostNvsSetCommitFails(false);
    FactoryStoreInit();
    Expect(HostNvsMigrated(), "the next boot retries migration after a commit failure");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    nvs_flash_erase();
    const uint32_t valid_cal[kZeroPosCount] = {2400, 600, 2400, 600, 1500};
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(valid_cal));
    HostNvsPutBlob("nvs_fab", "cal", "zero", "bad");
    {
        Settings cal("cal", false);
        std::string blob;
        Expect(!cal.GetBlob("zero", &blob),
               "an invalid factory calibration blob does not revive current nvs");
    }
    Expect(HostNvsHas("nvs", "cal", "zero"),
           "the old current nvs calibration is still present after the invalid factory blob");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    {
        Settings cal("cal", true);
        cal.EraseKey("zero");
    }
    Expect(!HostNvsHas("nvs_fab", "cal", "zero"), "EraseKey deletes the factory calibration");
    Expect(!HostNvsHas("nvs", "cal", "zero"), "EraseKey also deletes the current nvs calibration");
    {
        Settings cal("cal", false);
        std::string blob;
        Expect(!cal.GetBlob("zero", &blob), "after EraseKey the old nvs calibration does not return");
    }

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    {
        Settings display("display", true);
        display.SetString("theme", "dark");
    }
    Expect(!HostNvsHas("nvs_fab", "display", "theme"), "display writes stay off nvs_fab");
    Expect(HostNvsGetStr("nvs", "display", "theme") == "dark", "display writes stay on the current nvs");

    HostNvsReset();
    SeedCurrentRobot();
    HostFlashSetCal(flash_cal, kZeroPosCount);
    FactoryStoreInit();
    const uint32_t recalibrated[kZeroPosCount] = {2100, 700, 2200, 800, 1600};
    SetMotorFeedback(recalibrated);
    Expect(WriteZeroPos(), "recalibration after migration succeeds");
    Expect(HostNvsGetBlob("nvs_fab", "cal", "zero") == CalBlob(recalibrated),
           "recalibration writes the new factory calibration");
    Expect(HostNvsGetBlob("nvs", "cal", "zero") == CalBlob(recalibrated),
           "recalibration also writes the new current nvs calibration");
    HostNvsSetPartitionPresent(false);
    FactoryStoreInit();
    Expect(!FactoryStoreReady(), "nvs_fab can disappear after a recalibration");
    Expect(ReadZeroPos() && MotorsMatch(recalibrated),
           "after recalibration a missing nvs_fab uses the new current nvs calibration");
    Expect(HostFlashMatches(recalibrated),
           "the old current nvs calibration does not overwrite 0xFFF000");

    HostNvsReset();
    SeedCurrentRobot();
    HostNvsSetStrFailOnCall(2);
    FactoryStoreInit();
    Expect(FactoryStoreReady() && !FactoryStoreMigrated(),
           "a partial copy leaves migration unfinished");
    HostNvsSetStrFailOnCall(0);
    HostNvsPutBlob("nvs_fab", "cal", "zero", "bad");
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(nvs_cal));
    HostFlashSetCal(flash_only, kZeroPosCount);
    Expect(ReadZeroPos() && MotorsMatch(nvs_cal),
           "before migration finishes a valid nvs calibration wins over flash");

    HostNvsReset();
    HostNvsSetPartitionPresent(false);
    HostNvsPutBlob("nvs", "cal", "zero", CalBlob(nvs_cal));
    HostNvsSetOpenFails(true);
    FactoryStoreInit();
    SetMotorFeedback(recalibrated);
    Expect(!WriteZeroPos(), "a failed nvs open does not report calibration success");
    Expect(HostFlashMatches(recalibrated),
           "a failed nvs save still writes the flash calibration copy");
    HostNvsSetOpenFails(false);
    Expect(ReadZeroPos() && MotorsMatch(nvs_cal),
           "after a failed nvs open the old calibration still wins on the next boot");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    HostNvsSetWriteFails(true);
    SetMotorFeedback(recalibrated);
    const bool nvs_fail_saved = WriteZeroPos();
    HostNvsSetWriteFails(false);
    Expect(nvs_fail_saved, "a failed nvs write still finishes when flash saves");
    Expect(ReadZeroPos() && MotorsMatch(recalibrated),
           "after a failed nvs write the new flash calibration wins on the next boot");
    Expect(HostFlashMatches(recalibrated),
           "a failed nvs write still stores the new flash calibration");

    HostNvsReset();
    HostNvsSetPartitionPresent(false);
    HostNvsSetOpenFails(true);
    HostFlashSetCal(flash_cal, kZeroPosCount);
    FactoryStoreInit();
    SetMotorFeedback(recalibrated);
    HostFlashSetWriteFails(true);
    Expect(!WriteZeroPos(), "calibration fails when nvs and flash both fail");
    Expect(HostFlashMatches(flash_cal),
           "a failed save leaves the old flash calibration in place");
    HostFlashSetWriteFails(false);
    HostNvsSetOpenFails(false);

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    const uint32_t invalid_cal[kZeroPosCount] = {2400, 600, 199, 600, 1500};
    SetMotorFeedback(invalid_cal);
    HostClearNotification();
    Expect(!WriteZeroPos(), "an out-of-range calibration is rejected");
    Expect(std::string(HostLastNotification()) == "Calibración rechazada",
           "a rejected calibration notice is Spanish");

    const std::string partitions = ReadRepoFile("partitions/16m.csv");
    const std::string settings = ReadRepoFile("main/settings.cc");
    const std::string main_cc = ReadRepoFile("main/main.cc");
    const std::string puppy_board = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string application = ReadRepoFile("main/application.cc");
    const std::string docs = ReadRepoFile("docs/ZONA-FABRICA-PUPPY.md");
    const std::string blocks = ReadRepoFile("docs/RIG-BLOCKS-ARCHIVOS.md");
    const std::string ota = ReadRepoFile("main/ota.cc");
    const std::string websocket = ReadRepoFile("main/protocols/websocket_protocol.cc");
    const std::string robot = ReadRepoFile("main/boards/puppy/zero_pos_io.cc");
    const std::string factory_cc = ReadRepoFile("main/boards/puppy/factory_store.cc");
    Expect(!partitions.empty() && !settings.empty() && !main_cc.empty(),
           "factory sources are readable");
    Expect(PartitionLineHas(partitions, "nvs_fab", "0x10000", "0x6000"),
           "nvs_fab sits in the unused gap at 0x10000");
    Expect(PartitionLineHas(partitions, "nvs,", "0x9000", "0x4000"),
           "nvs keeps offset 0x9000 and size 0x4000");
    Expect(PartitionLineHas(partitions, "ota_0", "0x20000", "0x3f0000"),
           "ota_0 keeps offset and size");
    Expect(PartitionLineHas(partitions, "ota_1", "0x3f0000", "0x3f0000"), "ota_1 keeps size");
    Expect(PartitionLineHas(partitions, "assets", "0x800000", "8M"), "assets keeps offset and size");
    Expect(docs.find("`ota_1` | `0x410000`") != std::string::npos,
           "flash doc places ota_1 at 0x410000");
    Expect(docs.find("`ota_1` | `0x3f0000`") == std::string::npos,
           "flash doc does not use the ota_1 size as its offset");
    Expect(settings.find("nvs_open_from_partition") != std::string::npos,
           "Settings opens the factory partition on Puppy");
    Expect(settings.find("FactoryKeyIsProtected") != std::string::npos,
           "Settings routes factory keys through nvs_fab");
    Expect(settings.find("FactoryNamespaceUsesFactory") != std::string::npos,
           "Settings opens nvs_fab only for factory namespaces");
    Expect(settings.find("CONFIG_BOARD_TYPE_PUPPY") != std::string::npos,
           "factory Settings routing is Puppy only");
    Expect(main_cc.find("FactoryStoreInit") != std::string::npos, "Puppy boot initializes nvs_fab");
    Expect(main_cc.find("CONFIG_BOARD_TYPE_PUPPY") != std::string::npos, "nvs_fab init is Puppy only");
    Expect(puppy_board.find("nvs_flash_erase()") != std::string::npos,
           "the 3 s BOOT reset still erases the default nvs");
    Expect(puppy_board.find("nvs_fab") == std::string::npos, "the BOOT handler does not name nvs_fab");
    Expect(application.find("nvs_flash_erase()") != std::string::npos,
           "activation still erases the default nvs");
    Expect(main_cc.find("nvs_flash_erase()") != std::string::npos,
           "corrupt nvs recovery still erases the default nvs");
    Expect(main_cc.find("nvs_flash_erase_partition") == std::string::npos,
           "boot recovery does not erase nvs_fab");
    Expect(docs.find("nvs_partition_gen.py") != std::string::npos,
           "flash plan documents nvs_partition_gen.py");
    Expect(docs.find("build/rig-puppy.bin") != std::string::npos,
           "flash plan writes the Puppy binary rig-puppy.bin");
    Expect(docs.find("build/rig_omni.bin") == std::string::npos,
           "flash plan does not name the generic rig_omni binary");
    Expect(docs.find("0x8000") != std::string::npos, "flash plan writes the partition table at 0x8000");
    Expect(docs.find("otadata") != std::string::npos, "flash plan names otadata");
    Expect(docs.find("idf.py flash") != std::string::npos, "flash plan says idf.py flash writes otadata and assets");
    Expect(docs.find("0x0") != std::string::npos, "flash plan warns that a combined image from 0x0 can erase nvs");
    Expect(docs.find("OTA") != std::string::npos, "flash plan says an OTA does not change the partition table");
    Expect(blocks.find("nvs_fab") != std::string::npos, "RIG-Blocks doc names nvs_fab");
    Expect(blocks.find("Esa tabla no se cambió") == std::string::npos,
           "RIG-Blocks doc no longer says the partition table stayed unchanged");
    Expect(ota.find("FactoryOtaMayWriteBridgeKeys") != std::string::npos,
           "OTA gates factory websocket url and cf keys");
    Expect(ota.find("FactoryOtaBlocksWebsocketKey") != std::string::npos,
           "OTA applies the same host filter to websocket token");
    Expect(FactoryOtaBlocksWebsocketKey("url") && FactoryOtaBlocksWebsocketKey("cf_id") &&
               FactoryOtaBlocksWebsocketKey("cf_secret") && FactoryOtaBlocksWebsocketKey("token"),
           "OTA still blocks websocket url, cf_id, cf_secret, and token");
    Expect(!FactoryKeyIsProtected("websocket", "token"),
           "websocket token is not a factory protected key");
    Expect(ota.find("allow_url_write") == std::string::npos,
           "OTA does not keep the unused allow_url_write name");
    Expect(websocket.find("FactoryMaySendAccessSecret") != std::string::npos,
           "websocket refuses to send access secrets to a foreign host");
    Expect(robot.find("ChooseFactoryZeroPosSource") != std::string::npos,
           "calibration read order is the shared factory chooser");
    Expect(robot.find("FactoryStoreReady") != std::string::npos,
           "calibration keeps the main nvs-then-flash order when nvs_fab is missing");
    Expect(robot.find("FactoryStoreMigrated") != std::string::npos,
           "calibration reads current nvs only before migration finishes");
    Expect(robot.find("ReadZeroPos") != std::string::npos,
           "the host test source owns the real calibration reader");
    Expect(robot.find("static_assert(kZeroPosCount == MOTOR_NUM)") != std::string::npos,
           "calibration count is tied to MOTOR_NUM");
    Expect(robot.find("static_assert(kZeroPosFlashAddr == FLASH_ZERO_POS_ADDR)") != std::string::npos,
           "calibration flash address is tied to FLASH_ZERO_POS_ADDR");
    Expect(factory_cc.find("#include \"robot.h\"") == std::string::npos,
           "factory store does not include robot.h");
    Expect(factory_cc.find("kZeroPosFlashAddr") != std::string::npos,
           "factory store uses the shared flash calibration address");
    Expect(factory_cc.find("kZeroPosCount") != std::string::npos,
           "factory store uses the shared motor count");
    Expect(settings.find("kZeroPosCount") != std::string::npos,
           "Settings validates calibration with the shared motor count");
    Expect(settings.find("uint32_t data[5]") == std::string::npos,
           "Settings does not hardcode the motor count");

    const std::string destructor = SliceBetween(settings, "Settings::~Settings()",
                                                "bool Settings::UseFactory(");
    Expect(!destructor.empty(), "Settings destructor is present");
    Expect(destructor.find("ESP_LOGE") != std::string::npos,
           "a failed destructor commit is logged");
    const std::string puppy_destructor = SliceBetween(destructor, "#if defined(CONFIG_BOARD_TYPE_PUPPY)",
                                                      "#else");
    Expect(!puppy_destructor.empty() &&
               puppy_destructor.find("ESP_ERROR_CHECK(nvs_commit") == std::string::npos,
           "Puppy destructor commit does not abort");
    const std::string other_destructor = SliceBetween(destructor, "#else", "#endif");
    Expect(other_destructor.find("ESP_ERROR_CHECK(nvs_commit(nvs_handle_))") != std::string::npos,
           "non-Puppy destructor commit still uses ESP_ERROR_CHECK");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    int calibrate_mode = 1;
    const bool leaving_reject = true;
    SetMotorFeedback(invalid_cal);
    if (!WriteZeroPos()) {
        calibrate_mode = 1;
    } else {
        calibrate_mode = 0;
    }
    Expect(CalibrationExitRejected(leaving_reject, calibrate_mode),
           "a rejected calibration answers an error");

    calibrate_mode = 1;
    SetMotorFeedback(recalibrated);
    if (!WriteZeroPos()) {
        calibrate_mode = 1;
    } else {
        calibrate_mode = 0;
    }
    Expect(!CalibrationExitRejected(true, calibrate_mode),
           "a saved calibration still answers true");

    Expect(BootServoReplyWaitMs(20) > 20,
           "the boot servo reply window is longer than the rx cycle");
    Expect(BootServoReplyWaitMs(20) == 60,
           "the boot servo reply window is three rx cycles");

    short timed_fb[kZeroPosCount] = {};
    int last_wait_ms = 0;
    const short live_fb[kZeroPosCount] = {1500, 1500, 1500, 1500, 1500};
    BootCalibrationReadAll(
        timed_fb, kZeroPosCount, kBootServoReadAttempts, BootServoReplyWaitMs(20),
        [&](size_t) {},
        [&](size_t i) -> short {
            return last_wait_ms > 20 ? live_fb[i] : kServoFeedbackUnknown;
        },
        [&](int wait_ms) { last_wait_ms = wait_ms; });
    Expect(BootCalibrationChooseAction(timed_fb, kZeroPosCount) ==
               BootCalibrationBootAction::WaitForUser,
           "a reply that arrives after one rx cycle still counts as known");

    short short_window_fb[kZeroPosCount] = {};
    last_wait_ms = 0;
    BootCalibrationReadAll(
        short_window_fb, kZeroPosCount, kBootServoReadAttempts, 20,
        [&](size_t) {},
        [&](size_t i) -> short {
            return last_wait_ms > 20 ? live_fb[i] : kServoFeedbackUnknown;
        },
        [&](int wait_ms) { last_wait_ms = wait_ms; });
    Expect(BootCalibrationChooseAction(short_window_fb, kZeroPosCount) ==
               BootCalibrationBootAction::SkipInconclusive,
           "a 20 ms reply window misses a good servo answer");

    const short unknown_fb[kZeroPosCount] = {
        kServoFeedbackUnknown, kServoFeedbackUnknown, kServoFeedbackUnknown,
        kServoFeedbackUnknown, kServoFeedbackUnknown};
    Expect(BootCalibrationReadsNeedRetry(unknown_fb, kZeroPosCount),
           "an inconclusive servo read retries before the fallback");
    Expect(BootCalibrationChooseAction(unknown_fb, kZeroPosCount) ==
               BootCalibrationBootAction::SkipInconclusive,
           "after the last inconclusive try boot continues instead of hanging");
    const short mixed_fb[kZeroPosCount] = {1500, 1500, kServoFeedbackUnknown, 1500, 1500};
    Expect(BootCalibrationReadsNeedRetry(mixed_fb, kZeroPosCount),
           "one missing servo reply retries before the fallback");
    Expect(BootCalibrationChooseAction(mixed_fb, kZeroPosCount) ==
               BootCalibrationBootAction::SkipInconclusive,
           "one missing servo reply cannot hang boot after the last try");
    const short mixed_out_fb[kZeroPosCount] = {1500, 199, kServoFeedbackUnknown, 1500, 1500};
    Expect(!BootCalibrationReadsNeedRetry(mixed_out_fb, kZeroPosCount),
           "one out-of-range servo does not wait on a silent servo");
    Expect(BootCalibrationChooseAction(mixed_out_fb, kZeroPosCount) ==
               BootCalibrationBootAction::SkipOutOfRange,
           "one out-of-range servo plus one silent servo skips the wait");
    const short in_range_fb[kZeroPosCount] = {1500, 1500, 1500, 1500, 1500};
    Expect(BootCalibrationChooseAction(in_range_fb, kZeroPosCount) ==
               BootCalibrationBootAction::WaitForUser,
           "in-range uncalibrated boot still waits for calibration");
    const short out_fb[kZeroPosCount] = {1500, 1500, 199, 1500, 1500};
    Expect(BootCalibrationChooseAction(out_fb, kZeroPosCount) ==
               BootCalibrationBootAction::SkipOutOfRange,
           "an out-of-range servo skips the boot calibration wait");
    Expect(kBootCalibrationNoticeHoldMs >= 5000,
           "the skip warning stays up long enough to read");
    Expect(BootClickIgnoredDuringCalibration(1, false),
           "BOOT stays quiet while calibration wait is active");
    Expect(!BootClickIgnoredDuringCalibration(1, true),
           "BOOT stays responsive after the calibration wait is skipped");
    Expect(BootNvsEraseBlockedDuringCalibration(1),
           "a 3 s BOOT press cannot erase NVS while calibration mode is on");
    Expect(!BootNvsEraseBlockedDuringCalibration(0),
           "the normal 3 s BOOT erase still works outside calibration");
    Expect(!BootCalibrationWaitSkippedAfterEnter(true),
           "entering calibration again clears the wait-skipped flag");
    Expect(!BootCalibrationWaitSkippedAfterLeave(),
           "leaving calibration clears the wait-skipped flag");

    const std::string robot_cc = ReadRepoFile("main/boards/puppy/robot.cc");
    const std::string puppy_board_src = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string enter_shared = SliceBetween(robot_cc, "void EnterDogCalibration()",
                                                  "bool LeaveDogCalibration(");
    const std::string leave_shared = SliceBetween(robot_cc, "bool LeaveDogCalibration(",
                                                  "uint8_t LoadMotorLoad(");

    struct SkipFlagSim {
        bool wait_skipped = true;
        int stores = 0;
        void StoreBootCalibrationWaitSkipped(bool value) {
            wait_skipped = value;
            stores++;
        }
    };
    SkipFlagSim skip_sim;
    int calibrate_mode_after_skip = 1;
    if (leave_shared.find("StoreBootCalibrationWaitSkipped") != std::string::npos &&
        leave_shared.find("BootCalibrationWaitSkippedAfterLeave") != std::string::npos) {
        skip_sim.StoreBootCalibrationWaitSkipped(BootCalibrationWaitSkippedAfterLeave());
    }
    calibrate_mode_after_skip = 0;
    if (enter_shared.find("StoreBootCalibrationWaitSkipped") != std::string::npos &&
        enter_shared.find("BootCalibrationWaitSkippedAfterEnter") != std::string::npos) {
        skip_sim.StoreBootCalibrationWaitSkipped(
            BootCalibrationWaitSkippedAfterEnter(skip_sim.wait_skipped));
    }
    calibrate_mode_after_skip = 1;
    Expect(skip_sim.stores == 2 && calibrate_mode_after_skip == 1 &&
               BootClickIgnoredDuringCalibration(calibrate_mode_after_skip, skip_sim.wait_skipped),
           "after a skipped boot wait, leaving and re-entering calibration ignores a BOOT click");
    Expect(BootNvsEraseBlockedDuringCalibration(calibrate_mode_after_skip),
           "NVS erase stays blocked after that re-entry");

    const std::string triple = SliceBetween(robot_cc, "void detect_triple_click()",
                                            "if (level == 1 && button_pressed)");
    const std::string tool_cal = SliceBetween(puppy_board_src, "void Calibrate(",
                                              "void ControlLaser(");
    Expect(triple.find("EnterDogCalibration()") != std::string::npos &&
               triple.find("LeaveDogCalibration(true)") != std::string::npos,
           "triple click enters and leaves through the shared calibration path");
    Expect(tool_cal.find("EnterDogCalibration()") != std::string::npos &&
               tool_cal.find("LeaveDogCalibration(false)") != std::string::npos,
           "the calibrate tool enters and leaves through the shared calibration path");
    Expect(leave_shared.find("if (!WriteZeroPos())") != std::string::npos,
           "a failed calibration save stays in calibration mode");
    Expect(leave_shared.find("SuppressNextBootClick()") != std::string::npos &&
               leave_shared.find("gpio_get_level") != std::string::npos,
           "triple click exit still suppresses the next click and waits for BOOT release");

    const std::string factory_h = ReadRepoFile("main/boards/puppy/factory_store.h");
    const std::string factory_cc_src = ReadRepoFile("main/boards/puppy/factory_store.cc");
    const std::string settings_src = ReadRepoFile("main/settings.cc");
    const std::string zero_io = ReadRepoFile("main/boards/puppy/zero_pos_io.cc");
    Expect(factory_h.find("kFactoryProtectedKeys") != std::string::npos,
           "protected factory keys come from one list");
    Expect(factory_cc_src.find("kFactoryProtectedKeys") != std::string::npos,
           "migration copies the protected factory key list");
    Expect(FactoryProtectedBlobsHaveMigration(),
           "every protected blob key has a factory migration");
    Expect(factory_cc_src.find("CopyCalIfNeeded") != std::string::npos,
           "cal/zero is the migrated protected blob");
    Expect(settings_src.find("NvsReadString") != std::string::npos &&
               factory_cc_src.find("NvsReadString") != std::string::npos,
           "Settings and factory store share one NVS string reader");
    Expect(settings_src.find("NvsReadBlob") != std::string::npos &&
               factory_cc_src.find("NvsReadBlob") != std::string::npos,
           "Settings and factory store share one NVS blob reader");
    Expect(settings_src.find("WriteHandle") != std::string::npos,
           "Settings writes share one factory-or-current decision");
    Expect(zero_io.find("ReadStoredZeroPosCopies") != std::string::npos &&
               factory_cc_src.find("CurrentNvsReadValidatedCal") != std::string::npos &&
               factory_cc_src.find("FactoryStoreReadValidatedCal") != std::string::npos,
           "saved calibration is read and validated in one place");
    Expect(settings_src.find("FactoryCalibrationMayReadCurrentNvs") != std::string::npos &&
               zero_io.find("FactoryCalibrationMayReadCurrentNvs") != std::string::npos,
           "calibration fallback to current nvs is decided in one place");
    Expect(!FactoryCalibrationMayReadCurrentNvs(true, true),
           "after migration a leftover current nvs calibration is not reused");
    Expect(FactoryCalibrationMayReadCurrentNvs(true, false),
           "before migration current nvs calibration may still be read");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    HostNvsSetCommitFails(true);
    {
        Settings display("display", true);
        display.SetString("theme", "dark");
    }
    {
        Settings cal("cal", true);
        const uint32_t zeros[kZeroPosCount] = {2400, 600, 2400, 600, 1500};
        Expect(cal.SetBlob("zero", CalBlob(zeros)), "factory calibration write still accepts the blob");
    }
    HostNvsSetCommitFails(false);
    Expect(true, "a failed nvs_commit in the Settings destructor does not abort");

    HostNvsReset();
    SeedCurrentRobot();
    FactoryStoreInit();
    HostNvsSetWriteFails(true);
    {
        Settings display("display", true);
        display.SetString("theme", "dark");
        display.SetInt("brightness", 40);
        display.SetBool("sleep_mode", true);
    }
    HostNvsSetWriteFails(false);
    Expect(!HostNvsHas("nvs", "display", "theme"),
           "a failed Puppy SetString does not store the value");
    Expect(true, "a failed Puppy SetString, SetInt, or SetBool does not abort");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "factory_store_test passed\n";
    return 0;
}
