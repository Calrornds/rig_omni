#pragma once

#include "zero_pos_store.h"

#include <stddef.h>

inline constexpr short kServoFeedbackUnknown = -1;
inline constexpr int kBootServoReadAttempts = 3;
inline constexpr int kBootServoReplyWaitFactor = 3;
inline constexpr int kBootCalibrationNoticeMs = 10000;
inline constexpr int kBootCalibrationNoticeHoldMs = 5000;

enum class BootCalibrationBootAction {
    WaitForUser,
    SkipOutOfRange,
    SkipInconclusive,
};

inline bool ServoFeedbackKnown(short fb) {
    return fb != kServoFeedbackUnknown;
}

inline int BootServoReplyWaitMs(int rx_interval_ms) {
    if (rx_interval_ms <= 0) {
        return kBootServoReplyWaitFactor;
    }
    return rx_interval_ms * kBootServoReplyWaitFactor;
}

inline bool BootCalibrationAnyKnownOutOfRange(const short* fb, size_t count) {
    if (fb == nullptr || count == 0) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!ServoFeedbackKnown(fb[i])) {
            continue;
        }
        if (fb[i] < static_cast<short>(kZeroPosMin) ||
            fb[i] > static_cast<short>(kZeroPosMax)) {
            return true;
        }
    }
    return false;
}

inline bool BootCalibrationAllKnown(const short* fb, size_t count) {
    if (fb == nullptr || count == 0) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!ServoFeedbackKnown(fb[i])) {
            return false;
        }
    }
    return true;
}

inline bool BootCalibrationReadsNeedRetry(const short* fb, size_t count) {
    return !BootCalibrationAnyKnownOutOfRange(fb, count) &&
           !BootCalibrationAllKnown(fb, count);
}

inline BootCalibrationBootAction BootCalibrationChooseAction(const short* fb, size_t count) {
    if (BootCalibrationAnyKnownOutOfRange(fb, count)) {
        return BootCalibrationBootAction::SkipOutOfRange;
    }
    if (!BootCalibrationAllKnown(fb, count)) {
        return BootCalibrationBootAction::SkipInconclusive;
    }
    return BootCalibrationBootAction::WaitForUser;
}

inline bool BootCalibrationShouldSkipWait(const short* fb, size_t count) {
    return BootCalibrationChooseAction(fb, count) != BootCalibrationBootAction::WaitForUser;
}

template <typename RequestFn, typename SampleFn, typename DelayFn>
inline void BootCalibrationReadAll(short* fb, size_t count, int attempts, int wait_ms,
                                   RequestFn request, SampleFn sample, DelayFn delay) {
    if (fb == nullptr || count == 0) {
        return;
    }
    for (int attempt = 0; attempt < attempts; ++attempt) {
        for (size_t i = 0; i < count; ++i) {
            request(i);
            delay(wait_ms);
            fb[i] = sample(i);
        }
        if (!BootCalibrationReadsNeedRetry(fb, count)) {
            return;
        }
    }
}

inline bool CalibrationExitRejected(bool leaving, int calibrate_mode_after) {
    return leaving && calibrate_mode_after == 1;
}

inline bool BootClickIgnoredDuringCalibration(int calibrate_mode, bool wait_skipped) {
    return calibrate_mode == 1 && !wait_skipped;
}

inline bool BootNvsEraseBlockedDuringCalibration(int calibrate_mode) {
    return calibrate_mode == 1;
}

inline bool BootCalibrationWaitSkippedAfterEnter(bool wait_skipped) {
    (void)wait_skipped;
    return false;
}

inline bool BootCalibrationWaitSkippedAfterLeave() {
    return false;
}
