#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint32_t kZeroPosMin = 200;
inline constexpr uint32_t kZeroPosMax = 2800;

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
