#include "../main/boards/puppy/factory_store.h"
#include "../main/boards/puppy/zero_pos_store.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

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

struct MemStore {
    std::map<std::string, std::string> factory;
    std::map<std::string, std::string> current;
    std::vector<uint32_t> flash_cal;
    bool factory_ready = true;
    bool migrated = false;
};

std::string Key(const char* ns, const char* key) {
    return std::string(ns) + "/" + key;
}

bool Has(const std::map<std::string, std::string>& store, const std::string& key) {
    return store.find(key) != store.end();
}

std::string ReadValue(const MemStore& store, const char* ns, const char* key) {
    const std::string id = Key(ns, key);
    switch (ChooseFactoryReadSource(store.factory_ready, Has(store.factory, id),
                                    Has(store.current, id))) {
        case FactoryReadSource::Factory:
            return store.factory.at(id);
        case FactoryReadSource::Current:
            return store.current.at(id);
        case FactoryReadSource::None:
            return {};
    }
    return {};
}

void WriteValue(MemStore* store, const char* ns, const char* key, const std::string& value) {
    const std::string id = Key(ns, key);
    if (FactoryWriteGoesToFactory(store->factory_ready, ns, key)) {
        store->factory[id] = value;
        return;
    }
    store->current[id] = value;
}

bool FlashCalValid(const MemStore& store) {
    return store.flash_cal.size() == 5 &&
           ZeroPosBlockValid(store.flash_cal.data(), store.flash_cal.size());
}

void Migrate(MemStore* store) {
    if (!store->factory_ready || store->migrated) {
        return;
    }
    const char* keys[][2] = {{"websocket", "url"},
                             {"websocket", "cf_id"},
                             {"websocket", "cf_secret"}};
    for (const auto& pair : keys) {
        const std::string id = Key(pair[0], pair[1]);
        if (FactoryShouldCopyOnMigrate(store->migrated, Has(store->factory, id),
                                       Has(store->current, id))) {
            store->factory[id] = store->current[id];
        }
    }
    const std::string cal_id = Key("cal", "zero");
    const bool nvs_valid = Has(store->current, cal_id);
    if (FactoryShouldCopyOnMigrate(store->migrated, Has(store->factory, cal_id),
                                   nvs_valid || FlashCalValid(*store))) {
        switch (ChooseFactoryCalMigrateSource(nvs_valid, FlashCalValid(*store))) {
            case FactoryCalMigrateSource::Nvs:
                store->factory[cal_id] = store->current[cal_id];
                break;
            case FactoryCalMigrateSource::Flash:
                store->factory[cal_id] = "flash-cal";
                break;
            case FactoryCalMigrateSource::None:
                break;
        }
    }
    store->migrated = true;
}

void EraseDefaultNvs(MemStore* store) {
    if (!FactoryEraseTouchesFactoryPartition()) {
        store->current.clear();
    }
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

}  // namespace

int main() {
    Expect(FactoryKeyIsProtected("websocket", "url"), "websocket url is a factory key");
    Expect(FactoryKeyIsProtected("websocket", "cf_id"), "websocket cf_id is a factory key");
    Expect(FactoryKeyIsProtected("websocket", "cf_secret"), "websocket cf_secret is a factory key");
    Expect(FactoryKeyIsProtected("cal", "zero"), "cal zero is a factory key");
    Expect(!FactoryKeyIsProtected("websocket", "token"), "websocket token stays on the current nvs");
    Expect(!FactoryKeyIsProtected("wifi", "ssid"), "wifi ssid stays on the current nvs");
    Expect(!FactoryEraseTouchesFactoryPartition(),
           "a full nvs erase does not touch the factory partition");

    Expect(ChooseFactoryReadSource(true, true, true) == FactoryReadSource::Factory,
           "factory wins when both copies exist");
    Expect(ChooseFactoryReadSource(true, false, true) == FactoryReadSource::Current,
           "current nvs is used when factory lacks the key");
    Expect(ChooseFactoryReadSource(false, true, true) == FactoryReadSource::Current,
           "without the factory partition the current nvs is used");
    Expect(ChooseFactoryReadSource(true, false, false) == FactoryReadSource::None,
           "a missing key stays missing");

    Expect(FactoryWriteGoesToFactory(true, "websocket", "url"),
           "a factory url write goes to nvs_fab");
    Expect(!FactoryWriteGoesToFactory(false, "websocket", "url"),
           "without nvs_fab a url write stays on the current nvs");
    Expect(!FactoryWriteGoesToFactory(true, "wifi", "ssid"),
           "wifi writes stay on the current nvs");

    Expect(FactoryShouldCopyOnMigrate(false, false, true),
           "first boot copies a current value that factory lacks");
    Expect(!FactoryShouldCopyOnMigrate(true, false, true),
           "after migration a leftover current value is not copied");
    Expect(!FactoryShouldCopyOnMigrate(false, true, true),
           "migration does not overwrite a factory value");

    Expect(ChooseFactoryCalMigrateSource(true, true) == FactoryCalMigrateSource::Nvs,
           "calibration migration prefers nvs cal/zero");
    Expect(ChooseFactoryCalMigrateSource(false, true) == FactoryCalMigrateSource::Flash,
           "calibration migration uses 0xFFF000 when nvs is empty");
    Expect(ChooseFactoryCalMigrateSource(false, false) == FactoryCalMigrateSource::None,
           "calibration migration copies nothing when both sources are empty");

    MemStore robot;
    robot.current[Key("websocket", "url")] = "wss://bridge.example/ws";
    robot.current[Key("websocket", "cf_id")] = "id-placeholder";
    robot.current[Key("websocket", "cf_secret")] = "secret-placeholder";
    robot.current[Key("cal", "zero")] = "nvs-cal";
    robot.current[Key("wifi", "ssid")] = "lab-ssid";
    robot.flash_cal = {2400, 600, 2400, 600, 1500};
    Migrate(&robot);
    Expect(robot.factory[Key("websocket", "url")] == "wss://bridge.example/ws",
           "first boot copies websocket url into nvs_fab");
    Expect(robot.factory[Key("websocket", "cf_id")] == "id-placeholder",
           "first boot copies cf_id into nvs_fab");
    Expect(robot.factory[Key("websocket", "cf_secret")] == "secret-placeholder",
           "first boot copies cf_secret into nvs_fab");
    Expect(robot.factory[Key("cal", "zero")] == "nvs-cal",
           "first boot copies nvs calibration into nvs_fab");
    Expect(robot.migrated, "first boot marks migration done in nvs_fab");

    EraseDefaultNvs(&robot);
    Expect(ReadValue(robot, "websocket", "url") == "wss://bridge.example/ws",
           "after a full nvs erase the factory url is still read");
    Expect(ReadValue(robot, "websocket", "cf_id") == "id-placeholder",
           "after a full nvs erase the factory cf_id is still read");
    Expect(ReadValue(robot, "websocket", "cf_secret") == "secret-placeholder",
           "after a full nvs erase the factory cf_secret is still read");
    Expect(ReadValue(robot, "cal", "zero") == "nvs-cal",
           "after a full nvs erase the factory calibration is still read");
    Expect(ReadValue(robot, "wifi", "ssid").empty(),
           "after a full nvs erase wifi credentials are gone");

    robot.current[Key("websocket", "url")] = "wss://old.example/ws";
    robot.current[Key("cal", "zero")] = "old-nvs-cal";
    robot.flash_cal = {2100, 700, 2200, 800, 1600};
    Migrate(&robot);
    Expect(ReadValue(robot, "websocket", "url") == "wss://bridge.example/ws",
           "after migration and reset an old nvs url does not replace nvs_fab");
    Expect(ReadValue(robot, "cal", "zero") == "nvs-cal",
           "after migration and reset an old calibration does not replace nvs_fab");

    WriteValue(&robot, "websocket", "url", "wss://new.example/ws");
    WriteValue(&robot, "cal", "zero", "new-cal");
    Expect(ReadValue(robot, "websocket", "url") == "wss://new.example/ws",
           "a new url written after migration replaces nvs_fab");
    Expect(ReadValue(robot, "cal", "zero") == "new-cal",
           "a new calibration written after migration replaces nvs_fab");

    MemStore flash_only;
    flash_only.flash_cal = {2400, 600, 2400, 600, 1500};
    Migrate(&flash_only);
    Expect(flash_only.factory[Key("cal", "zero")] == "flash-cal",
           "first boot copies a valid 0xFFF000 calibration when nvs has none");

    MemStore no_factory;
    no_factory.factory_ready = false;
    no_factory.current[Key("websocket", "url")] = "wss://bridge.example/ws";
    WriteValue(&no_factory, "websocket", "url", "wss://next.example/ws");
    Expect(ReadValue(no_factory, "websocket", "url") == "wss://next.example/ws",
           "without nvs_fab reads and writes use the current nvs");
    Expect(no_factory.factory.empty(), "without nvs_fab nothing is written to factory");

    const std::string partitions = ReadRepoFile("partitions/16m.csv");
    const std::string settings = ReadRepoFile("main/settings.cc");
    const std::string main_cc = ReadRepoFile("main/main.cc");
    const std::string puppy_board = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string application = ReadRepoFile("main/application.cc");
    Expect(!partitions.empty() && !settings.empty() && !main_cc.empty(),
           "factory sources are readable");
    Expect(PartitionLineHas(partitions, "nvs_fab", "0x10000", "0x6000"),
           "nvs_fab sits in the unused gap at 0x10000");
    Expect(PartitionLineHas(partitions, "nvs,", "0x9000", "0x4000"),
           "nvs keeps offset 0x9000 and size 0x4000");
    Expect(PartitionLineHas(partitions, "ota_0", "0x20000", "0x3f0000"),
           "ota_0 keeps offset and size");
    Expect(PartitionLineHas(partitions, "ota_1", "0x3f0000", "0x3f0000"),
           "ota_1 keeps size");
    Expect(PartitionLineHas(partitions, "assets", "0x800000", "8M"),
           "assets keeps offset and size");
    Expect(settings.find("nvs_open_from_partition") != std::string::npos,
           "Settings opens the factory partition on Puppy");
    Expect(settings.find("FactoryKeyIsProtected") != std::string::npos,
           "Settings routes factory keys through nvs_fab");
    Expect(settings.find("CONFIG_BOARD_TYPE_PUPPY") != std::string::npos,
           "factory Settings routing is Puppy only");
    Expect(main_cc.find("FactoryStoreInit") != std::string::npos,
           "Puppy boot initializes nvs_fab");
    Expect(main_cc.find("CONFIG_BOARD_TYPE_PUPPY") != std::string::npos,
           "nvs_fab init is Puppy only");
    Expect(puppy_board.find("nvs_flash_erase()") != std::string::npos,
           "the 3 s BOOT reset still erases the default nvs");
    Expect(puppy_board.find("nvs_fab") == std::string::npos,
           "the BOOT handler does not name nvs_fab");
    Expect(application.find("nvs_flash_erase()") != std::string::npos,
           "activation still erases the default nvs");
    Expect(main_cc.find("nvs_flash_erase()") != std::string::npos,
           "corrupt nvs recovery still erases the default nvs");
    Expect(main_cc.find("nvs_flash_erase_partition") == std::string::npos,
           "boot recovery does not erase nvs_fab");
    Expect(ReadRepoFile("docs/ZONA-FABRICA-PUPPY.md").find("nvs_partition_gen.py") !=
               std::string::npos,
           "flash plan documents nvs_partition_gen.py");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "factory_store_test passed\n";
    return 0;
}

bool FactoryStoreReady() {
    return false;
}

void FactoryStoreInit() {}
