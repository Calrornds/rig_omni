#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

inline constexpr const char* kFactoryPartitionName = "nvs_fab";
inline constexpr const char* kFactoryMetaNs = "factory";
inline constexpr const char* kFactoryMigratedKey = "migrated";

struct FactoryProtectedKey {
    const char* ns;
    const char* key;
    bool blob;
};

inline constexpr FactoryProtectedKey kFactoryProtectedKeys[] = {
    {"websocket", "url", false},
    {"websocket", "cf_id", false},
    {"websocket", "cf_secret", false},
    {"wifi", "ota_url", false},
    {"cal", "zero", true},
};

inline constexpr size_t kFactoryProtectedKeyCount =
    sizeof(kFactoryProtectedKeys) / sizeof(kFactoryProtectedKeys[0]);

inline constexpr bool FactoryCStringEq(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) {
        return a == b;
    }
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

inline constexpr bool FactoryProtectedBlobHasMigration(const FactoryProtectedKey& key) {
    return key.blob && FactoryCStringEq(key.ns, "cal") && FactoryCStringEq(key.key, "zero");
}

inline constexpr bool FactoryProtectedBlobsHaveMigration() {
    for (size_t i = 0; i < kFactoryProtectedKeyCount; i++) {
        if (kFactoryProtectedKeys[i].blob &&
            !FactoryProtectedBlobHasMigration(kFactoryProtectedKeys[i])) {
            return false;
        }
    }
    return true;
}

static_assert(FactoryProtectedBlobsHaveMigration(),
              "every protected blob key needs a factory migration");

inline bool FactoryNamespaceUsesFactory(const char* ns) {
    if (ns == nullptr) {
        return false;
    }
    for (size_t i = 0; i < kFactoryProtectedKeyCount; i++) {
        if (std::strcmp(ns, kFactoryProtectedKeys[i].ns) == 0) {
            return true;
        }
    }
    return false;
}

inline bool FactoryKeyIsProtected(const char* ns, const char* key) {
    if (ns == nullptr || key == nullptr) {
        return false;
    }
    for (size_t i = 0; i < kFactoryProtectedKeyCount; i++) {
        if (std::strcmp(ns, kFactoryProtectedKeys[i].ns) == 0 &&
            std::strcmp(key, kFactoryProtectedKeys[i].key) == 0) {
            return true;
        }
    }
    return false;
}

inline bool FactoryOtaBlocksWebsocketKey(const char* key) {
    if (key == nullptr) {
        return false;
    }
    return FactoryKeyIsProtected("websocket", key) || std::strcmp(key, "token") == 0;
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
bool FactoryStoreReadValidatedCal(uint32_t* data);
bool CurrentNvsReadValidatedCal(uint32_t* data);
