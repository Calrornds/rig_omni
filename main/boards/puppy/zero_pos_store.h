#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint32_t kZeroPosMin = 200;
inline constexpr uint32_t kZeroPosMax = 2800;
inline constexpr size_t kZeroPosCount = 5;
inline constexpr uint32_t kZeroPosFlashAddr = 0xFFF000;

inline bool ZeroPosInRange(uint32_t value) {
    return value >= kZeroPosMin && value <= kZeroPosMax;
}

inline bool ZeroPosBlockValid(const uint32_t* data, size_t count) {
    if (data == nullptr || count == 0) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!ZeroPosInRange(data[i])) {
            return false;
        }
    }
    return true;
}

enum class ZeroPosSource {
    None,
    Nvs,
    Flash,
};

inline ZeroPosSource ChooseZeroPosSource(bool nvs_valid, bool flash_valid) {
    if (nvs_valid) {
        return ZeroPosSource::Nvs;
    }
    if (flash_valid) {
        return ZeroPosSource::Flash;
    }
    return ZeroPosSource::None;
}

enum class FactoryZeroPosSource {
    None,
    Factory,
    Nvs,
    Flash,
};

inline FactoryZeroPosSource ChooseFactoryZeroPosSource(bool factory_ready, bool migrated,
                                                       bool fab_valid, bool flash_valid,
                                                       bool nvs_valid) {
    if (factory_ready && fab_valid) {
        return FactoryZeroPosSource::Factory;
    }
    if (!factory_ready) {
        if (nvs_valid) {
            return FactoryZeroPosSource::Nvs;
        }
        if (flash_valid) {
            return FactoryZeroPosSource::Flash;
        }
        return FactoryZeroPosSource::None;
    }
    if (!migrated && nvs_valid) {
        return FactoryZeroPosSource::Nvs;
    }
    if (flash_valid) {
        return FactoryZeroPosSource::Flash;
    }
    return FactoryZeroPosSource::None;
}

inline bool ZeroPosBlocksEqual(const uint32_t* left, const uint32_t* right, size_t count) {
    if (left == nullptr || right == nullptr || count == 0) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

inline bool ZeroPosFlashNeedsRewrite(bool nvs_valid, bool flash_valid, bool blocks_equal) {
    return nvs_valid && flash_valid && !blocks_equal;
}

inline bool ZeroPosShouldDropStaleNvs(bool nvs_saved) {
    return !nvs_saved;
}

inline bool FactoryCalibrationMayReadCurrentNvs(bool factory_ready, bool migrated) {
    return !factory_ready || !migrated;
}
