#pragma once

#include <cstring>
#include <string>

inline constexpr const char* kFactoryPartitionName = "nvs_fab";
inline constexpr const char* kFactoryMetaNs = "factory";
inline constexpr const char* kFactoryMigratedKey = "migrated";

inline bool FactoryNamespaceUsesFactory(const char* ns) {
    if (ns == nullptr) {
        return false;
    }
    return std::strcmp(ns, "websocket") == 0 || std::strcmp(ns, "cal") == 0 ||
           std::strcmp(ns, "wifi") == 0;
}

inline bool FactoryKeyIsProtected(const char* ns, const char* key) {
    if (ns == nullptr || key == nullptr) {
        return false;
    }
    if (std::strcmp(ns, "websocket") == 0) {
        return std::strcmp(key, "url") == 0 || std::strcmp(key, "cf_id") == 0 ||
               std::strcmp(key, "cf_secret") == 0;
    }
    if (std::strcmp(ns, "wifi") == 0) {
        return std::strcmp(key, "ota_url") == 0;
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

inline bool FactoryOtaMayWriteBridgeKeys(bool factory_ready, bool factory_has_ota_url,
                                         bool check_matches_factory_ota,
                                         bool check_matches_effective_ota,
                                         bool response_from_default_check_server) {
    if (!factory_ready) {
        return true;
    }
    if (response_from_default_check_server) {
        return false;
    }
    if (factory_has_ota_url) {
        return check_matches_factory_ota;
    }
    return check_matches_effective_ota;
}

inline bool FactoryMaySendAccessSecret(bool factory_ready, bool factory_has_url,
                                       bool connect_host_matches_factory_url) {
    if (!factory_ready || !factory_has_url) {
        return true;
    }
    return connect_host_matches_factory_url;
}

bool FactoryStoreReady();
bool FactoryStoreMigrated();
void FactoryStoreInit();
bool FactoryStoreReadString(const char* ns, const char* key, std::string* value);
bool FactoryStoreReadBlob(const char* ns, const char* key, std::string* value);
