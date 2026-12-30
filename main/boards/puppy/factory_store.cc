#include "factory_store.h"

#include "zero_pos_store.h"

#include <esp_flash.h>
#include <esp_log.h>
#include <esp_partition.h>
#include <nvs.h>
#include <nvs_flash.h>

#include <cstring>
#include <string>

#define TAG "FactoryStore"

namespace {

bool g_factory_ready = false;

bool OpenPartition(const char* partition, const char* ns, nvs_open_mode_t mode, nvs_handle_t* handle) {
    return nvs_open_from_partition(partition, ns, mode, handle) == ESP_OK;
}

bool ReadString(nvs_handle_t handle, const char* key, std::string* value) {
    size_t length = 0;
    if (nvs_get_str(handle, key, nullptr, &length) != ESP_OK) {
        return false;
    }
    value->assign(length, '\0');
    if (nvs_get_str(handle, key, value->data(), &length) != ESP_OK) {
        value->clear();
        return false;
    }
    while (!value->empty() && value->back() == '\0') {
        value->pop_back();
    }
    return true;
}

bool ReadBlob(nvs_handle_t handle, const char* key, std::string* value) {
    size_t length = 0;
    if (nvs_get_blob(handle, key, nullptr, &length) != ESP_OK) {
        return false;
    }
    value->assign(length, '\0');
    if (length == 0) {
        return true;
    }
    if (nvs_get_blob(handle, key, value->data(), &length) != ESP_OK) {
        value->clear();
        return false;
    }
    value->resize(length);
    return true;
}

bool FactoryHasString(const char* ns, const char* key) {
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, ns, NVS_READONLY, &handle)) {
        return false;
    }
    std::string value;
    const bool found = ReadString(handle, key, &value);
    nvs_close(handle);
    return found;
}

bool CurrentHasString(const char* ns, const char* key) {
    nvs_handle_t handle = 0;
    if (nvs_open(ns, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    std::string value;
    const bool found = ReadString(handle, key, &value);
    nvs_close(handle);
    return found;
}

// Copies are additive. The current nvs keep their values, so older firmware or
// a board still on the old partition table can recover those previous values.
bool CopyStringIfNeeded(bool migrated, const char* ns, const char* key) {
    const bool factory_has = FactoryHasString(ns, key);
    const bool current_has = CurrentHasString(ns, key);
    if (!FactoryShouldCopyOnMigrate(migrated, factory_has, current_has)) {
        return true;
    }
    nvs_handle_t src = 0;
    nvs_handle_t dst = 0;
    if (nvs_open(ns, NVS_READONLY, &src) != ESP_OK) {
        ESP_LOGW(TAG, "factory copy could not open current %s", ns);
        return false;
    }
    std::string value;
    if (!ReadString(src, key, &value) ||
        !OpenPartition(kFactoryPartitionName, ns, NVS_READWRITE, &dst)) {
        nvs_close(src);
        ESP_LOGW(TAG, "factory copy could not read or open %s/%s", ns, key);
        return false;
    }
    const bool wrote = nvs_set_str(dst, key, value.c_str()) == ESP_OK && nvs_commit(dst) == ESP_OK;
    nvs_close(dst);
    nvs_close(src);
    if (!wrote) {
        ESP_LOGW(TAG, "factory copy failed for %s/%s", ns, key);
    }
    return wrote;
}

bool ReadCurrentCal(uint32_t* data) {
    nvs_handle_t handle = 0;
    if (nvs_open("cal", NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    std::string blob;
    const bool ok = ReadBlob(handle, "zero", &blob) && blob.size() == sizeof(uint32_t) * kZeroPosCount;
    nvs_close(handle);
    if (!ok) {
        return false;
    }
    memcpy(data, blob.data(), blob.size());
    return ZeroPosBlockValid(data, kZeroPosCount);
}

bool ReadFlashCal(uint32_t* data) {
    if (esp_flash_read(NULL, data, kZeroPosFlashAddr, sizeof(uint32_t) * kZeroPosCount) != ESP_OK) {
        return false;
    }
    return ZeroPosBlockValid(data, kZeroPosCount);
}

bool FactoryHasCal() {
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, "cal", NVS_READONLY, &handle)) {
        return false;
    }
    std::string blob;
    const bool ok = ReadBlob(handle, "zero", &blob) && blob.size() == sizeof(uint32_t) * kZeroPosCount;
    nvs_close(handle);
    if (!ok) {
        return false;
    }
    uint32_t data[kZeroPosCount];
    memcpy(data, blob.data(), blob.size());
    return ZeroPosBlockValid(data, kZeroPosCount);
}

bool CopyCalIfNeeded(bool migrated) {
    uint32_t nvs_data[kZeroPosCount] = {0};
    uint32_t flash_data[kZeroPosCount] = {0};
    const bool nvs_valid = ReadCurrentCal(nvs_data);
    const bool flash_valid = ReadFlashCal(flash_data);
    const bool factory_has = FactoryHasCal();
    if (!FactoryShouldCopyOnMigrate(migrated, factory_has, nvs_valid || flash_valid)) {
        return true;
    }
    const uint32_t* source = nullptr;
    switch (ChooseFactoryCalMigrateSource(nvs_valid, flash_valid)) {
        case FactoryCalMigrateSource::Nvs:
            source = nvs_data;
            break;
        case FactoryCalMigrateSource::Flash:
            source = flash_data;
            break;
        case FactoryCalMigrateSource::None:
            return true;
    }
    nvs_handle_t dst = 0;
    if (!OpenPartition(kFactoryPartitionName, "cal", NVS_READWRITE, &dst)) {
        ESP_LOGW(TAG, "factory copy could not open cal");
        return false;
    }
    const bool wrote = nvs_set_blob(dst, "zero", source, sizeof(uint32_t) * kZeroPosCount) == ESP_OK &&
                       nvs_commit(dst) == ESP_OK;
    nvs_close(dst);
    if (!wrote) {
        ESP_LOGW(TAG, "factory copy failed for cal/zero");
    }
    return wrote;
}

bool MigrationDone() {
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, kFactoryMetaNs, NVS_READONLY, &handle)) {
        return false;
    }
    uint8_t value = 0;
    const bool done = nvs_get_u8(handle, kFactoryMigratedKey, &value) == ESP_OK && value != 0;
    nvs_close(handle);
    return done;
}

bool MarkMigrationDone() {
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, kFactoryMetaNs, NVS_READWRITE, &handle)) {
        ESP_LOGW(TAG, "factory migration mark could not open nvs_fab");
        return false;
    }
    const bool wrote = nvs_set_u8(handle, kFactoryMigratedKey, 1) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    if (!wrote) {
        ESP_LOGW(TAG, "factory migration mark failed");
    }
    return wrote;
}

void MigrateFactoryStore() {
    const bool migrated = MigrationDone();
    if (migrated) {
        return;
    }
    const bool copied = CopyStringIfNeeded(migrated, "websocket", "url") &&
                        CopyStringIfNeeded(migrated, "websocket", "cf_id") &&
                        CopyStringIfNeeded(migrated, "websocket", "cf_secret") &&
                        CopyStringIfNeeded(migrated, "wifi", "ota_url") &&
                        CopyCalIfNeeded(migrated);
    if (!copied) {
        ESP_LOGW(TAG, "factory migration incomplete, will retry on the next boot");
        return;
    }
    if (!MarkMigrationDone()) {
        ESP_LOGW(TAG, "factory migration copies landed, mark failed, will retry");
    }
}

}  // namespace

bool FactoryStoreReady() {
    return g_factory_ready;
}

bool FactoryStoreMigrated() {
    return g_factory_ready && MigrationDone();
}

bool FactoryStoreReadBlob(const char* ns, const char* key, std::string* value) {
    if (!g_factory_ready || ns == nullptr || key == nullptr || value == nullptr) {
        return false;
    }
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, ns, NVS_READONLY, &handle)) {
        return false;
    }
    const bool found = ReadBlob(handle, key, value);
    nvs_close(handle);
    return found;
}

bool FactoryStoreReadString(const char* ns, const char* key, std::string* value) {
    if (!g_factory_ready || ns == nullptr || key == nullptr || value == nullptr) {
        return false;
    }
    nvs_handle_t handle = 0;
    if (!OpenPartition(kFactoryPartitionName, ns, NVS_READONLY, &handle)) {
        return false;
    }
    const bool found = ReadString(handle, key, value);
    nvs_close(handle);
    return found;
}

void FactoryStoreInit() {
    g_factory_ready = false;
    const esp_partition_t* partition =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS,
                                 kFactoryPartitionName);
    if (partition == nullptr) {
        ESP_LOGW(TAG, "nvs_fab is missing, using the default nvs");
        return;
    }
    const esp_err_t err = nvs_flash_init_partition(kFactoryPartitionName);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_fab init failed, using the default nvs");
        return;
    }
    g_factory_ready = true;
    MigrateFactoryStore();
}
