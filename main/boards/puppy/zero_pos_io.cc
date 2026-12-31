#ifdef ZERO_POS_HOST
#include "zero_pos_host_api.h"
#else
#include "robot.h"
#include "motor.h"
#include "board.h"
#include "display.h"
#include "settings.h"
#include "zero_pos_store.h"
#include "factory_store.h"
#include "assets/lang_config.h"
#endif

#include <esp_flash.h>
#include <nvs.h>
#include <stdio.h>
#include <string.h>
#include <string>

static_assert(kZeroPosCount == MOTOR_NUM);
static_assert(kZeroPosFlashAddr == FLASH_ZERO_POS_ADDR);

extern uint16_t zero_buffer_default[MOTOR_NUM];

static bool ApplyZeroPosData(const uint32_t* data) {
    if (!ZeroPosBlockValid(data, MOTOR_NUM)) {
        return false;
    }
    for (int i = 0; i < MOTOR_NUM; i++) {
        motor[i].ZeroPos = data[i];
    }
    return true;
}

static bool SaveZeroPosNvs(const uint32_t* data) {
    Settings settings("cal", true);
    std::string blob(reinterpret_cast<const char*>(data), sizeof(uint32_t) * MOTOR_NUM);
    return settings.SetBlob("zero", blob);
}

static void DropStaleZeroPosNvs() {
    Settings settings("cal", true);
    settings.EraseKey("zero");
}

static bool ReadStoredNvsZeroPos(uint32_t* data) {
    if (data == nullptr) {
        return false;
    }
    std::string blob;
    uint32_t fab_data[MOTOR_NUM] = {0};
    uint32_t nvs_data[MOTOR_NUM] = {0};
    bool fab_valid = false;
    bool nvs_valid = false;
    if (FactoryStoreReadBlob("cal", "zero", &blob) && blob.size() == sizeof(fab_data)) {
        memcpy(fab_data, blob.data(), sizeof(fab_data));
        fab_valid = ZeroPosBlockValid(fab_data, MOTOR_NUM);
    }
    const bool factory_ready = FactoryStoreReady();
    const bool migrated = FactoryStoreMigrated();
    if (!factory_ready || !migrated) {
        Settings settings("cal", false);
        if (settings.GetBlob("zero", &blob) && blob.size() == sizeof(nvs_data)) {
            memcpy(nvs_data, blob.data(), sizeof(nvs_data));
            nvs_valid = ZeroPosBlockValid(nvs_data, MOTOR_NUM);
        }
    }
    switch (ChooseFactoryZeroPosSource(factory_ready, migrated, fab_valid, false, nvs_valid)) {
        case FactoryZeroPosSource::Factory:
            memcpy(data, fab_data, sizeof(fab_data));
            return true;
        case FactoryZeroPosSource::Nvs:
            memcpy(data, nvs_data, sizeof(nvs_data));
            return true;
        case FactoryZeroPosSource::Flash:
        case FactoryZeroPosSource::None:
            return false;
    }
    return false;
}

static bool StoredNvsZeroPosMatches(const uint32_t* data) {
    uint32_t stored[MOTOR_NUM] = {0};
    return ReadStoredNvsZeroPos(stored) && ZeroPosBlocksEqual(stored, data, MOTOR_NUM);
}

static bool StoredNvsZeroPosPresent() {
    uint32_t stored[MOTOR_NUM] = {0};
    return ReadStoredNvsZeroPos(stored);
}

static bool NvsCalibrationStoreReadable() {
    nvs_handle_t handle = 0;
    if (nvs_open("cal", NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    nvs_close(handle);
    if (!FactoryStoreReady()) {
        return true;
    }
    handle = 0;
    if (nvs_open_from_partition("nvs_fab", "cal", NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    nvs_close(handle);
    return true;
}

static bool SaveZeroPosFlash(const uint32_t* data) {
    esp_err_t err = esp_flash_erase_region(NULL, FLASH_ZERO_POS_ADDR, 4096);
    if (err != ESP_OK) {
        printf("Failed to erase zero position flash region");
        return false;
    }
    err = esp_flash_write(NULL, data, FLASH_ZERO_POS_ADDR, sizeof(uint32_t) * MOTOR_NUM);
    if (err != ESP_OK) {
        printf("Failed to write zero position to flash");
        return false;
    }
    return true;
}

bool WriteZeroPos(){
    uint32_t data[MOTOR_NUM];
    for(int i=0;i<MOTOR_NUM;i++){
        data[i] = motor[i].FbPos;
        printf("write zeropos [%d]: %d\r\n", i, motor[i].FbPos);
    }
    if (!ZeroPosBlockValid(data, MOTOR_NUM)) {
        printf("Rejected zero position outside 200 to 2800");
        auto display = Board::GetInstance().GetDisplay();
        if (display != nullptr) {
            display->ShowNotification(Lang::Strings::CALIBRATION_REJECTED());
        }
        return false;
    }
    for(int i=0;i<MOTOR_NUM;i++){
        motor[i].ZeroPos = data[i];
    }
    bool nvs_saved = SaveZeroPosNvs(data) && StoredNvsZeroPosMatches(data);
    if (!nvs_saved) {
        printf("Failed to write zero position to NVS");
    }
    if (ZeroPosShouldDropStaleNvs(nvs_saved)) {
        DropStaleZeroPosNvs();
        nvs_saved = StoredNvsZeroPosMatches(data);
    }
    const bool flash_saved = SaveZeroPosFlash(data);
    if (!flash_saved) {
        printf("Failed to write zero position to flash");
    }
    if (nvs_saved) {
        return true;
    }
    if (!NvsCalibrationStoreReadable() || StoredNvsZeroPosPresent()) {
        return false;
    }
    return flash_saved;
}

bool ReadZeroPos(){
    uint32_t fab_data[MOTOR_NUM] = {0};
    uint32_t nvs_data[MOTOR_NUM] = {0};
    uint32_t flash_data[MOTOR_NUM] = {0};
    bool fab_valid = false;
    bool nvs_valid = false;
    bool flash_valid = false;
    std::string blob;
    if (FactoryStoreReadBlob("cal", "zero", &blob) && blob.size() == sizeof(fab_data)) {
        memcpy(fab_data, blob.data(), sizeof(fab_data));
        fab_valid = ZeroPosBlockValid(fab_data, MOTOR_NUM);
    }
    esp_err_t err = esp_flash_read(NULL, flash_data, FLASH_ZERO_POS_ADDR, sizeof(flash_data));
    if (err == ESP_OK) {
        flash_valid = ZeroPosBlockValid(flash_data, MOTOR_NUM);
    }
    const bool factory_ready = FactoryStoreReady();
    const bool migrated = FactoryStoreMigrated();
    if (!factory_ready || !migrated) {
        Settings settings("cal", false);
        if (settings.GetBlob("zero", &blob) && blob.size() == sizeof(nvs_data)) {
            memcpy(nvs_data, blob.data(), sizeof(nvs_data));
            nvs_valid = ZeroPosBlockValid(nvs_data, MOTOR_NUM);
        }
    }
    switch (ChooseFactoryZeroPosSource(factory_ready, migrated, fab_valid, flash_valid, nvs_valid)) {
        case FactoryZeroPosSource::Factory:
            if (!ApplyZeroPosData(fab_data)) {
                return false;
            }
            if (ZeroPosFlashNeedsRewrite(fab_valid, flash_valid,
                                         ZeroPosBlocksEqual(fab_data, flash_data, MOTOR_NUM))) {
                SaveZeroPosFlash(fab_data);
            }
            return true;
        case FactoryZeroPosSource::Nvs:
            if (!ApplyZeroPosData(nvs_data)) {
                return false;
            }
            if (ZeroPosFlashNeedsRewrite(nvs_valid, flash_valid,
                                         ZeroPosBlocksEqual(nvs_data, flash_data, MOTOR_NUM))) {
                SaveZeroPosFlash(nvs_data);
            }
            return true;
        case FactoryZeroPosSource::Flash:
            if (!ApplyZeroPosData(flash_data)) {
                return false;
            }
            SaveZeroPosNvs(flash_data);
            return true;
        case FactoryZeroPosSource::None:
            for(int i=0;i<MOTOR_NUM;i++){
                motor[i].ZeroPos = zero_buffer_default[i];
            }
            return false;
    }
    return false;
}
