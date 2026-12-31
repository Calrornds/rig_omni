#ifndef SETTINGS_H
#define SETTINGS_H

#include <string>
#include <nvs_flash.h>

#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif

class Settings {
public:
    Settings(const std::string& ns, bool read_write = false);
    ~Settings();

    std::string GetString(const std::string& key, const std::string& default_value = "");
    void SetString(const std::string& key, const std::string& value);
    int32_t GetInt(const std::string& key, int32_t default_value = 0);
    void SetInt(const std::string& key, int32_t value);
    bool GetBool(const std::string& key, bool default_value = false);
    void SetBool(const std::string& key, bool value);
    void EraseKey(const std::string& key);
    void EraseAll();
    bool GetBlob(const std::string& key, std::string* value);
    bool SetBlob(const std::string& key, const std::string& value);

private:
    std::string ns_;
    nvs_handle_t nvs_handle_ = 0;
    bool read_write_ = false;
    bool dirty_ = false;
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    nvs_handle_t nvs_fab_handle_ = 0;
    bool fab_dirty_ = false;
    bool UseFactory(const std::string& key) const;
    nvs_handle_t WriteHandle(const std::string& key, bool* factory) const;
    void MarkWritten(bool factory);
#endif
};

#endif
