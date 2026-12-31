#pragma once

#include <nvs.h>

#include <string>

inline bool NvsReadString(nvs_handle_t handle, const char* key, std::string* value) {
    if (handle == 0 || key == nullptr || value == nullptr) {
        return false;
    }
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

inline bool NvsReadBlob(nvs_handle_t handle, const char* key, std::string* value) {
    if (handle == 0 || key == nullptr || value == nullptr) {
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
    if (nvs_get_blob(handle, key, value->data(), &length) != ESP_OK) {
        value->clear();
        return false;
    }
    value->resize(length);
    return true;
}
