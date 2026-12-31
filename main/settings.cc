#include "settings.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

#include <cstring>

#if defined(CONFIG_BOARD_TYPE_PUPPY)
#include "factory_store.h"
#include "nvs_read.h"
#include "zero_pos_store.h"
#else
namespace {

bool ReadNvsString(nvs_handle_t handle, const char* key, std::string* value) {
    if (handle == 0 || value == nullptr) {
        return false;
    }
    size_t length = 0;
    if (nvs_get_str(handle, key, nullptr, &length) != ESP_OK) {
        return false;
    }
    value->resize(length);
    if (nvs_get_str(handle, key, value->data(), &length) != ESP_OK) {
        value->clear();
        return false;
    }
    while (!value->empty() && value->back() == '\0') {
        value->pop_back();
    }
    return true;
}

bool ReadNvsBlob(nvs_handle_t handle, const char* key, std::string* value) {
    if (handle == 0 || value == nullptr) {
        return false;
    }
    size_t length = 0;
    if (nvs_get_blob(handle, key, nullptr, &length) != ESP_OK) {
        return false;
    }
    value->assign(length, '\0');
    if (length == 0) {
        return true;
    }
    if (nvs_get_blob(handle, key, &(*value)[0], &length) != ESP_OK) {
        value->clear();
        return false;
    }
    value->resize(length);
    return true;
}

}  // namespace
#endif

#define TAG "Settings"

Settings::Settings(const std::string& ns, bool read_write) : ns_(ns), read_write_(read_write) {
    nvs_open(ns.c_str(), read_write_ ? NVS_READWRITE : NVS_READONLY, &nvs_handle_);
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (FactoryStoreReady() && FactoryNamespaceUsesFactory(ns.c_str())) {
        nvs_open_from_partition(kFactoryPartitionName, ns.c_str(),
                                read_write_ ? NVS_READWRITE : NVS_READONLY, &nvs_fab_handle_);
    }
#endif
}

Settings::~Settings() {
    if (nvs_handle_ != 0) {
        if (read_write_ && dirty_) {
#if defined(CONFIG_BOARD_TYPE_PUPPY)
            esp_err_t err = nvs_commit(nvs_handle_);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "nvs_commit failed: %d", static_cast<int>(err));
            }
#else
            ESP_ERROR_CHECK(nvs_commit(nvs_handle_));
#endif
        }
        nvs_close(nvs_handle_);
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (nvs_fab_handle_ != 0) {
        if (read_write_ && fab_dirty_) {
            esp_err_t err = nvs_commit(nvs_fab_handle_);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "nvs_commit failed: %d", static_cast<int>(err));
            }
        }
        nvs_close(nvs_fab_handle_);
    }
#endif
}

#if defined(CONFIG_BOARD_TYPE_PUPPY)
bool Settings::UseFactory(const std::string& key) const {
    return nvs_fab_handle_ != 0 && FactoryKeyIsProtected(ns_.c_str(), key.c_str());
}

nvs_handle_t Settings::WriteHandle(const std::string& key, bool* factory) const {
    const bool use_factory = UseFactory(key);
    if (factory != nullptr) {
        *factory = use_factory;
    }
    return use_factory ? nvs_fab_handle_ : nvs_handle_;
}

void Settings::MarkWritten(bool factory) {
    if (factory) {
        fab_dirty_ = true;
        return;
    }
    dirty_ = true;
}
#endif

std::string Settings::GetString(const std::string& key, const std::string& default_value) {
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (UseFactory(key)) {
        std::string factory_value;
        if (NvsReadString(nvs_fab_handle_, key.c_str(), &factory_value)) {
            return factory_value;
        }
    }
    std::string value;
    if (!NvsReadString(nvs_handle_, key.c_str(), &value)) {
        return default_value;
    }
    return value;
#else
    std::string value;
    if (!ReadNvsString(nvs_handle_, key.c_str(), &value)) {
        return default_value;
    }
    return value;
#endif
}

void Settings::SetString(const std::string& key, const std::string& value) {
    if (!read_write_) {
        ESP_LOGW(TAG, "Namespace %s is not open for writing", ns_.c_str());
        return;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    bool factory = false;
    const nvs_handle_t handle = WriteHandle(key, &factory);
    esp_err_t err = nvs_set_str(handle, key.c_str(), value.c_str());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str failed: %d", static_cast<int>(err));
        return;
    }
    MarkWritten(factory);
#else
    ESP_ERROR_CHECK(nvs_set_str(nvs_handle_, key.c_str(), value.c_str()));
    dirty_ = true;
#endif
}

int32_t Settings::GetInt(const std::string& key, int32_t default_value) {
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (UseFactory(key)) {
        int32_t factory_value = 0;
        if (nvs_get_i32(nvs_fab_handle_, key.c_str(), &factory_value) == ESP_OK) {
            return factory_value;
        }
    }
#endif
    if (nvs_handle_ == 0) {
        return default_value;
    }

    int32_t value;
    if (nvs_get_i32(nvs_handle_, key.c_str(), &value) != ESP_OK) {
        return default_value;
    }
    return value;
}

void Settings::SetInt(const std::string& key, int32_t value) {
    if (!read_write_) {
        ESP_LOGW(TAG, "Namespace %s is not open for writing", ns_.c_str());
        return;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    bool factory = false;
    const nvs_handle_t handle = WriteHandle(key, &factory);
    esp_err_t err = nvs_set_i32(handle, key.c_str(), value);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i32 failed: %d", static_cast<int>(err));
        return;
    }
    MarkWritten(factory);
#else
    ESP_ERROR_CHECK(nvs_set_i32(nvs_handle_, key.c_str(), value));
    dirty_ = true;
#endif
}

bool Settings::GetBool(const std::string& key, bool default_value) {
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (UseFactory(key)) {
        uint8_t factory_value = 0;
        if (nvs_get_u8(nvs_fab_handle_, key.c_str(), &factory_value) == ESP_OK) {
            return factory_value != 0;
        }
    }
#endif
    if (nvs_handle_ == 0) {
        return default_value;
    }

    uint8_t value;
    if (nvs_get_u8(nvs_handle_, key.c_str(), &value) != ESP_OK) {
        return default_value;
    }
    return value != 0;
}

void Settings::SetBool(const std::string& key, bool value) {
    if (!read_write_) {
        ESP_LOGW(TAG, "Namespace %s is not open for writing", ns_.c_str());
        return;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    bool factory = false;
    const nvs_handle_t handle = WriteHandle(key, &factory);
    esp_err_t err = nvs_set_u8(handle, key.c_str(), value ? 1 : 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_u8 failed: %d", static_cast<int>(err));
        return;
    }
    MarkWritten(factory);
#else
    ESP_ERROR_CHECK(nvs_set_u8(nvs_handle_, key.c_str(), value ? 1 : 0));
    dirty_ = true;
#endif
}

void Settings::EraseKey(const std::string& key) {
    if (!read_write_) {
        ESP_LOGW(TAG, "Namespace %s is not open for writing", ns_.c_str());
        return;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (UseFactory(key)) {
        auto fab_ret = nvs_erase_key(nvs_fab_handle_, key.c_str());
        if (fab_ret == ESP_OK) {
            fab_dirty_ = true;
        } else if (fab_ret != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(TAG, "Failed to erase factory key %s/%s", ns_.c_str(), key.c_str());
        }
        auto ret = nvs_erase_key(nvs_handle_, key.c_str());
        if (ret == ESP_OK) {
            dirty_ = true;
        } else if (ret != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(TAG, "Failed to erase key %s/%s", ns_.c_str(), key.c_str());
        }
        return;
    }
    auto ret = nvs_erase_key(nvs_handle_, key.c_str());
    if (ret == ESP_OK) {
        dirty_ = true;
    } else if (ret != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "Failed to erase key %s/%s", ns_.c_str(), key.c_str());
    }
#else
    auto ret = nvs_erase_key(nvs_handle_, key.c_str());
    if (ret != ESP_ERR_NVS_NOT_FOUND) {
        ESP_ERROR_CHECK(ret);
        dirty_ = true;
    }
#endif
}

bool Settings::GetBlob(const std::string& key, std::string* value) {
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (UseFactory(key) && NvsReadBlob(nvs_fab_handle_, key.c_str(), value)) {
        if (ns_ == "cal" && key == "zero") {
            if (value->size() == sizeof(uint32_t) * kZeroPosCount) {
                uint32_t data[kZeroPosCount];
                memcpy(data, value->data(), sizeof(data));
                if (ZeroPosBlockValid(data, kZeroPosCount)) {
                    return true;
                }
            }
            value->clear();
            if (!FactoryCalibrationMayReadCurrentNvs(FactoryStoreReady(), FactoryStoreMigrated())) {
                return false;
            }
        } else {
            return true;
        }
    } else if (UseFactory(key) && ns_ == "cal" && key == "zero" &&
               !FactoryCalibrationMayReadCurrentNvs(FactoryStoreReady(), FactoryStoreMigrated())) {
        return false;
    }
    return NvsReadBlob(nvs_handle_, key.c_str(), value);
#else
    return ReadNvsBlob(nvs_handle_, key.c_str(), value);
#endif
}

bool Settings::SetBlob(const std::string& key, const std::string& value) {
    if (!read_write_) {
        return false;
    }
    const void* data = value.empty() ? static_cast<const void*>("") : static_cast<const void*>(value.data());
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    bool factory = false;
    const nvs_handle_t handle = WriteHandle(key, &factory);
    if (handle == 0) {
        return false;
    }
    esp_err_t err = nvs_set_blob(handle, key.c_str(), data, value.size());
    if (err != ESP_OK) {
        return false;
    }
    MarkWritten(factory);
    if (factory && ns_ == "cal" && key == "zero") {
        if (nvs_handle_ == 0) {
            return false;
        }
        err = nvs_set_blob(nvs_handle_, key.c_str(), data, value.size());
        if (err != ESP_OK) {
            return false;
        }
        dirty_ = true;
    }
    return true;
#else
    if (nvs_handle_ == 0) {
        return false;
    }
    esp_err_t err = nvs_set_blob(nvs_handle_, key.c_str(), data, value.size());
    if (err != ESP_OK) {
        return false;
    }
    dirty_ = true;
    return true;
#endif
}

void Settings::EraseAll() {
    if (read_write_) {
        ESP_ERROR_CHECK(nvs_erase_all(nvs_handle_));
    } else {
        ESP_LOGW(TAG, "Namespace %s is not open for writing", ns_.c_str());
    }
}
