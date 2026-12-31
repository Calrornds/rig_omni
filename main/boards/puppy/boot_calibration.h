#pragma once

#include "zero_pos_store.h"

#include <stddef.h>

inline constexpr short kServoFeedbackUnknown = -1;
inline constexpr int kBootServoReadAttempts = 3;

inline bool ServoFeedbackKnown(short fb) {
    return fb != kServoFeedbackUnknown;
}

inline bool BootCalibrationShouldSkipWait(const short* fb, size_t count) {
    if (fb == nullptr || count == 0) {
        return false;
    }
    bool any_out = false;
    for (size_t i = 0; i < count; i++) {
        if (!ServoFeedbackKnown(fb[i])) {
            return false;
        }
        if (fb[i] < static_cast<short>(kZeroPosMin) ||
            fb[i] > static_cast<short>(kZeroPosMax)) {
            any_out = true;
        }
    }
    return any_out;
}

inline bool CalibrationExitRejected(bool leaving, int calibrate_mode_after) {
    return leaving && calibrate_mode_after == 1;
}

inline bool BootClickIgnoredDuringCalibration(int calibrate_mode, bool wait_skipped) {
    return calibrate_mode == 1 && !wait_skipped;
}
