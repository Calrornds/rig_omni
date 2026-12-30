#pragma once

#include <cstring>

inline constexpr const char* kFactoryPartitionName = "nvs_fab";
inline constexpr const char* kFactoryMetaNs = "factory";
inline constexpr const char* kFactoryMigratedKey = "migrated";

inline bool FactoryKeyIsProtected(const char* ns, const char* key) {
    if (ns == nullptr || key == nullptr) {
        return false;
    }
    if (std::strcmp(ns, "websocket") == 0) {
        return std::strcmp(key, "url") == 0 || std::strcmp(key, "cf_id") == 0 ||
               std::strcmp(key, "cf_secret") == 0;
    }
    return std::strcmp(ns, "cal") == 0 && std::strcmp(key, "zero") == 0;
}

enum class FactoryReadSource {
    None,
    Factory,
    Current,
};

inline FactoryReadSource ChooseFactoryReadSource(bool factory_ready, bool factory_has,
                                                 bool current_has) {
    if (factory_ready && factory_has) {
        return FactoryReadSource::Factory;
    }
    if (current_has) {
        return FactoryReadSource::Current;
    }
    return FactoryReadSource::None;
}

inline bool FactoryWriteGoesToFactory(bool factory_ready, const char* ns, const char* key) {
    return factory_ready && FactoryKeyIsProtected(ns, key);
}

inline bool FactoryShouldCopyOnMigrate(bool migrated, bool factory_has, bool current_has) {
    return !migrated && !factory_has && current_has;
}

inline bool FactoryEraseTouchesFactoryPartition() {
    return false;
}

enum class FactoryCalMigrateSource {
    None,
    Nvs,
    Flash,
};

inline FactoryCalMigrateSource ChooseFactoryCalMigrateSource(bool nvs_valid, bool flash_valid) {
    if (nvs_valid) {
        return FactoryCalMigrateSource::Nvs;
    }
    if (flash_valid) {
        return FactoryCalMigrateSource::Flash;
    }
    return FactoryCalMigrateSource::None;
}

bool FactoryStoreReady();
void FactoryStoreInit();
