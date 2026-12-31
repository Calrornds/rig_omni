#include "nvs_host.h"

#include "esp_flash.h"
#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

enum class Kind { Str, Blob, U8 };

struct Value {
    Kind kind = Kind::Str;
    std::string bytes;
};

struct Handle {
    std::string partition;
    std::string ns;
    nvs_open_mode_t mode = NVS_READONLY;
};

std::map<std::string, std::map<std::string, std::map<std::string, Value>>> g_store;
std::map<nvs_handle_t, Handle> g_handles;
nvs_handle_t g_next = 1;
bool g_partition_present = true;
bool g_init_fails = false;
int g_set_str_fail_budget = 0;
int g_set_str_calls = 0;
int g_set_str_fail_on_call = 0;
bool g_commit_fails = false;
bool g_open_fails = false;
bool g_write_fails = false;
bool g_flash_write_fails = false;
bool g_flash_cal_valid = false;
uint32_t g_flash_cal[5] = {};
esp_partition_t g_fab_partition = {
    ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, 0x10000, 0x6000, "nvs_fab"};

Value* Find(const std::string& partition, const std::string& ns, const char* key) {
    auto pit = g_store.find(partition);
    if (pit == g_store.end()) {
        return nullptr;
    }
    auto nit = pit->second.find(ns);
    if (nit == pit->second.end()) {
        return nullptr;
    }
    auto kit = nit->second.find(key);
    if (kit == nit->second.end()) {
        return nullptr;
    }
    return &kit->second;
}

Handle* GetHandle(nvs_handle_t handle) {
    auto it = g_handles.find(handle);
    if (it == g_handles.end()) {
        return nullptr;
    }
    return &it->second;
}

esp_err_t Open(const char* partition, const char* name, nvs_open_mode_t mode, nvs_handle_t* out) {
    if (partition == nullptr || name == nullptr || out == nullptr) {
        return ESP_FAIL;
    }
    if (g_open_fails && std::strcmp(partition, "nvs") == 0) {
        return ESP_FAIL;
    }
    if (std::strcmp(partition, "nvs_fab") == 0 && !g_partition_present) {
        return ESP_FAIL;
    }
    const nvs_handle_t handle = g_next++;
    g_handles[handle] = Handle{partition, name, mode};
    *out = handle;
    return ESP_OK;
}

}  // namespace

void HostNvsReset() {
    g_store.clear();
    g_handles.clear();
    g_next = 1;
    g_partition_present = true;
    g_init_fails = false;
    g_set_str_fail_budget = 0;
    g_set_str_calls = 0;
    g_set_str_fail_on_call = 0;
    g_commit_fails = false;
    g_open_fails = false;
    g_write_fails = false;
    g_flash_write_fails = false;
    g_flash_cal_valid = false;
}

void HostNvsSetPartitionPresent(bool present) { g_partition_present = present; }

void HostNvsSetInitFails(bool fails) { g_init_fails = fails; }

void HostNvsSetStrFailBudget(int remaining_failures) { g_set_str_fail_budget = remaining_failures; }

void HostNvsSetStrFailOnCall(int call_number) { g_set_str_fail_on_call = call_number; }

void HostNvsSetCommitFails(bool fails) { g_commit_fails = fails; }

void HostNvsSetOpenFails(bool fails) { g_open_fails = fails; }

void HostNvsSetWriteFails(bool fails) { g_write_fails = fails; }

void HostFlashSetWriteFails(bool fails) { g_flash_write_fails = fails; }

void HostNvsEraseDefault() { g_store["nvs"].clear(); }

void HostFlashSetCal(const uint32_t* data, size_t count) {
    if (data == nullptr || count != 5) {
        g_flash_cal_valid = false;
        return;
    }
    std::memcpy(g_flash_cal, data, sizeof(g_flash_cal));
    g_flash_cal_valid = true;
}

void HostFlashClearCal() { g_flash_cal_valid = false; }

bool HostNvsHas(const char* partition, const char* ns, const char* key) {
    return Find(partition, ns, key) != nullptr;
}

std::string HostNvsGetStr(const char* partition, const char* ns, const char* key) {
    Value* value = Find(partition, ns, key);
    if (value == nullptr || value->kind != Kind::Str) {
        return {};
    }
    return value->bytes;
}

void HostNvsPutStr(const char* partition, const char* ns, const char* key, const std::string& value) {
    g_store[partition][ns][key] = Value{Kind::Str, value};
}

void HostNvsPutBlob(const char* partition, const char* ns, const char* key, const std::string& value) {
    g_store[partition][ns][key] = Value{Kind::Blob, value};
}

std::string HostNvsGetBlob(const char* partition, const char* ns, const char* key) {
    Value* value = Find(partition, ns, key);
    if (value == nullptr || value->kind != Kind::Blob) {
        return {};
    }
    return value->bytes;
}

bool HostNvsMigrated() {
    Value* value = Find("nvs_fab", "factory", "migrated");
    return value != nullptr && value->kind == Kind::U8 && !value->bytes.empty() &&
           static_cast<unsigned char>(value->bytes[0]) != 0;
}

esp_err_t nvs_open(const char* name, nvs_open_mode_t open_mode, nvs_handle_t* out_handle) {
    return Open("nvs", name, open_mode, out_handle);
}

esp_err_t nvs_open_from_partition(const char* part_name, const char* name, nvs_open_mode_t open_mode,
                                  nvs_handle_t* out_handle) {
    return Open(part_name, name, open_mode, out_handle);
}

void nvs_close(nvs_handle_t handle) { g_handles.erase(handle); }

esp_err_t nvs_commit(nvs_handle_t handle) {
    if (GetHandle(handle) == nullptr) {
        return ESP_ERR_NVS_INVALID_HANDLE;
    }
    if (g_commit_fails) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t nvs_get_str(nvs_handle_t handle, const char* key, char* out_value, size_t* length) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || key == nullptr || length == nullptr) {
        return ESP_FAIL;
    }
    Value* value = Find(h->partition, h->ns, key);
    if (value == nullptr || value->kind != Kind::Str) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    const size_t needed = value->bytes.size() + 1;
    if (out_value == nullptr) {
        *length = needed;
        return ESP_OK;
    }
    if (*length < needed) {
        *length = needed;
        return ESP_FAIL;
    }
    std::memcpy(out_value, value->bytes.c_str(), needed);
    *length = needed;
    return ESP_OK;
}

esp_err_t nvs_set_str(nvs_handle_t handle, const char* key, const char* value) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE || key == nullptr || value == nullptr) {
        return ESP_FAIL;
    }
    g_set_str_calls++;
    if (g_write_fails) {
        return ESP_FAIL;
    }
    if (g_set_str_fail_on_call > 0 && g_set_str_calls == g_set_str_fail_on_call) {
        return ESP_FAIL;
    }
    if (g_set_str_fail_budget > 0) {
        g_set_str_fail_budget--;
        return ESP_FAIL;
    }
    g_store[h->partition][h->ns][key] = Value{Kind::Str, value};
    return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* out_value, size_t* length) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || key == nullptr || length == nullptr) {
        return ESP_FAIL;
    }
    Value* value = Find(h->partition, h->ns, key);
    if (value == nullptr || value->kind != Kind::Blob) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    if (out_value == nullptr) {
        *length = value->bytes.size();
        return ESP_OK;
    }
    if (*length < value->bytes.size()) {
        *length = value->bytes.size();
        return ESP_FAIL;
    }
    if (!value->bytes.empty()) {
        std::memcpy(out_value, value->bytes.data(), value->bytes.size());
    }
    *length = value->bytes.size();
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* value, size_t length) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE || key == nullptr) {
        return ESP_FAIL;
    }
    if (g_write_fails) {
        return ESP_FAIL;
    }
    std::string bytes;
    if (value != nullptr && length > 0) {
        bytes.assign(static_cast<const char*>(value), length);
    }
    g_store[h->partition][h->ns][key] = Value{Kind::Blob, bytes};
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t handle, const char* key) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE || key == nullptr) {
        return ESP_FAIL;
    }
    auto pit = g_store.find(h->partition);
    if (pit == g_store.end()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    auto nit = pit->second.find(h->ns);
    if (nit == pit->second.end() || nit->second.erase(key) == 0) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    return ESP_OK;
}

esp_err_t nvs_erase_all(nvs_handle_t handle) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE) {
        return ESP_FAIL;
    }
    g_store[h->partition][h->ns].clear();
    return ESP_OK;
}

esp_err_t nvs_get_i32(nvs_handle_t handle, const char* key, int32_t* out_value) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || key == nullptr || out_value == nullptr) {
        return ESP_FAIL;
    }
    Value* value = Find(h->partition, h->ns, key);
    if (value == nullptr || value->kind != Kind::Blob || value->bytes.size() != sizeof(int32_t)) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    std::memcpy(out_value, value->bytes.data(), sizeof(int32_t));
    return ESP_OK;
}

esp_err_t nvs_set_i32(nvs_handle_t handle, const char* key, int32_t value) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE || key == nullptr) {
        return ESP_FAIL;
    }
    if (g_write_fails) {
        return ESP_FAIL;
    }
    std::string bytes(reinterpret_cast<const char*>(&value), sizeof(value));
    g_store[h->partition][h->ns][key] = Value{Kind::Blob, bytes};
    return ESP_OK;
}

esp_err_t nvs_get_u8(nvs_handle_t handle, const char* key, uint8_t* out_value) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || key == nullptr || out_value == nullptr) {
        return ESP_FAIL;
    }
    Value* value = Find(h->partition, h->ns, key);
    if (value == nullptr || value->kind != Kind::U8 || value->bytes.empty()) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *out_value = static_cast<uint8_t>(value->bytes[0]);
    return ESP_OK;
}

esp_err_t nvs_set_u8(nvs_handle_t handle, const char* key, uint8_t value) {
    Handle* h = GetHandle(handle);
    if (h == nullptr || h->mode != NVS_READWRITE || key == nullptr) {
        return ESP_FAIL;
    }
    if (g_write_fails) {
        return ESP_FAIL;
    }
    g_store[h->partition][h->ns][key] = Value{Kind::U8, std::string(1, static_cast<char>(value))};
    return ESP_OK;
}

esp_err_t nvs_flash_init(void) { return ESP_OK; }

esp_err_t nvs_flash_init_partition(const char* partition_label) {
    if (partition_label == nullptr || std::strcmp(partition_label, "nvs_fab") != 0) {
        return ESP_FAIL;
    }
    if (!g_partition_present || g_init_fails) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t nvs_flash_erase(void) {
    HostNvsEraseDefault();
    return ESP_OK;
}

esp_err_t nvs_flash_erase_partition(const char* partition_label) {
    if (partition_label == nullptr) {
        return ESP_FAIL;
    }
    g_store[partition_label].clear();
    return ESP_OK;
}

const esp_partition_t* esp_partition_find_first(esp_partition_type_t type,
                                               esp_partition_subtype_t subtype, const char* label) {
    if (!g_partition_present || label == nullptr) {
        return nullptr;
    }
    if (type != ESP_PARTITION_TYPE_DATA || subtype != ESP_PARTITION_SUBTYPE_DATA_NVS) {
        return nullptr;
    }
    if (std::strcmp(label, "nvs_fab") != 0) {
        return nullptr;
    }
    return &g_fab_partition;
}

esp_err_t esp_flash_read(void* chip, void* buffer, uint32_t address, size_t length) {
    (void)chip;
    if (!g_flash_cal_valid || buffer == nullptr || address != 0xFFF000 || length != sizeof(g_flash_cal)) {
        return ESP_FAIL;
    }
    std::memcpy(buffer, g_flash_cal, length);
    return ESP_OK;
}

esp_err_t esp_flash_erase_region(void* chip, uint32_t address, size_t length) {
    (void)chip;
    if (g_flash_write_fails || address != 0xFFF000 || length != 4096) {
        return ESP_FAIL;
    }
    g_flash_cal_valid = false;
    return ESP_OK;
}

esp_err_t esp_flash_write(void* chip, const void* buffer, uint32_t address, size_t length) {
    (void)chip;
    if (g_flash_write_fails || buffer == nullptr || address != 0xFFF000 ||
        length != sizeof(g_flash_cal)) {
        return ESP_FAIL;
    }
    std::memcpy(g_flash_cal, buffer, length);
    g_flash_cal_valid = true;
    return ESP_OK;
}
