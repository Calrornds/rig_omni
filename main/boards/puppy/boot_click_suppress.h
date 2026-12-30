#pragma once

#include <stdint.h>

inline constexpr uint32_t kBootClickSuppressTimeoutMs = 2000;

struct BootClickSuppress {
    bool armed = false;
    uint32_t armed_at_ms = 0;
};

inline void ArmBootClickSuppress(BootClickSuppress* state, uint32_t now_ms) {
    if (state == nullptr) {
        return;
    }
    state->armed = true;
    state->armed_at_ms = now_ms;
}

inline void ClearBootClickSuppress(BootClickSuppress* state) {
    if (state == nullptr) {
        return;
    }
    state->armed = false;
}

inline bool BootClickSuppressExpired(const BootClickSuppress& state, uint32_t now_ms) {
    return state.armed && (now_ms - state.armed_at_ms) >= kBootClickSuppressTimeoutMs;
}

inline void ClearBootClickSuppressOnPress(BootClickSuppress* state, bool calibrate_mode,
                                          uint32_t now_ms) {
    if (state == nullptr) {
        return;
    }
    if (!calibrate_mode || BootClickSuppressExpired(*state, now_ms)) {
        ClearBootClickSuppress(state);
    }
}

inline bool ConsumeBootClickSuppress(BootClickSuppress* state, uint32_t now_ms) {
    if (state == nullptr || !state->armed) {
        return false;
    }
    const bool ignore = !BootClickSuppressExpired(*state, now_ms);
    state->armed = false;
    return ignore;
}
