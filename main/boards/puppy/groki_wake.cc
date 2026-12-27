#include "groki_wake.h"

#include <cstring>
#include <mutex>

namespace {

struct WakeState {
    GrokiWakePhase phase;
    GrokiWakeCancelReason cancel_reason;
    int64_t start_ms;
    bool started;
    bool owns_display;
    bool greeting_requested;
    bool greeting_given_up;
    const char* last_emotion;
};

std::mutex g_lock;
WakeState g_wake{
    GrokiWakePhase::Idle,
    GrokiWakeCancelReason::None,
    0,
    false,
    false,
    false,
    false,
    nullptr,
};

GrokiWakeFrame EmptyFrameLocked() {
    GrokiWakeFrame frame{};
    frame.phase = g_wake.phase;
    frame.cancel_reason = g_wake.cancel_reason;
    frame.emotion = nullptr;
    frame.apply_emotion = false;
    frame.request_greeting = false;
    frame.finished = g_wake.phase == GrokiWakePhase::Done || g_wake.phase == GrokiWakePhase::Cancelled ||
                     g_wake.phase == GrokiWakePhase::Idle;
    return frame;
}

bool LowBatteryLocked(const GrokiWakeGates& gates) {
    return gates.battery_known && gates.battery_percent < kGrokiWakeLowBatteryPercent;
}

GrokiWakeCancelReason CancelFromGatesLocked(const GrokiWakeGates& gates) {
    if (gates.emergency_stop) {
        return GrokiWakeCancelReason::Stop;
    }
    if (gates.interaction) {
        return GrokiWakeCancelReason::Interaction;
    }
    if (LowBatteryLocked(gates)) {
        return GrokiWakeCancelReason::LowBattery;
    }
    if (gates.calibration_or_safe) {
        return GrokiWakeCancelReason::Calibration;
    }
    return GrokiWakeCancelReason::None;
}

void ApplyCancelLocked(GrokiWakeCancelReason reason) {
    g_wake.phase = GrokiWakePhase::Cancelled;
    g_wake.cancel_reason = reason;
    g_wake.owns_display = false;
    g_wake.greeting_given_up = true;
}

bool EyesHaveOpened(int elapsed_ms) {
    return elapsed_ms >= kGrokiWakeOpenEndMs;
}

bool EmotionChangedLocked(const char* emotion) {
    if (emotion == nullptr) {
        return g_wake.last_emotion != nullptr;
    }
    if (g_wake.last_emotion == nullptr) {
        return true;
    }
    return std::strcmp(emotion, g_wake.last_emotion) != 0;
}

bool ActiveLocked() {
    return g_wake.started && g_wake.phase != GrokiWakePhase::Done &&
           g_wake.phase != GrokiWakePhase::Cancelled && g_wake.phase != GrokiWakePhase::Idle;
}

void ResetLocked() {
    g_wake = WakeState{
        GrokiWakePhase::Idle,
        GrokiWakeCancelReason::None,
        0,
        false,
        false,
        false,
        false,
        nullptr,
    };
}

int ElapsedLocked(int64_t now_ms) {
    if (!g_wake.started) {
        return 0;
    }
    int64_t elapsed = now_ms - g_wake.start_ms;
    if (elapsed < 0) {
        return 0;
    }
    if (elapsed > 60000) {
        return 60000;
    }
    return static_cast<int>(elapsed);
}

}  // namespace

void GrokiWakeReset() {
    std::lock_guard<std::mutex> lock(g_lock);
    ResetLocked();
}

void GrokiWakeStart(int64_t now_ms) {
    std::lock_guard<std::mutex> lock(g_lock);
    ResetLocked();
    g_wake.started = true;
    g_wake.start_ms = now_ms;
    g_wake.phase = GrokiWakePhase::Sleeping;
    g_wake.owns_display = true;
}

bool GrokiWakeLowBattery(const GrokiWakeGates& gates) {
    return !gates.battery_known || gates.battery_percent < kGrokiWakeLowBatteryPercent;
}

bool GrokiWakeGreetingAllowed(const GrokiWakeGates& gates) {
    if (!gates.servos_ready || !gates.audio_ready) {
        return false;
    }
    if (gates.emergency_stop || gates.interaction || gates.calibration_or_safe) {
        return false;
    }
    if (GrokiWakeLowBattery(gates)) {
        return false;
    }
    return true;
}

const char* GrokiWakeEmotionForPhase(GrokiWakePhase phase) {
    switch (phase) {
        case GrokiWakePhase::Sleeping:
            return "sleepy";
        case GrokiWakePhase::Opening:
            return "relaxed";
        case GrokiWakePhase::Blink:
            return "winking";
        case GrokiWakePhase::Happy:
            return "happy";
        case GrokiWakePhase::Done:
            return "neutral";
        case GrokiWakePhase::Idle:
        case GrokiWakePhase::Cancelled:
            return nullptr;
        default:
            return nullptr;
    }
}

GrokiWakePhase GrokiWakePhaseAtElapsed(int elapsed_ms) {
    if (elapsed_ms < 0) {
        elapsed_ms = 0;
    }
    if (elapsed_ms < kGrokiWakeSleepEndMs) {
        return GrokiWakePhase::Sleeping;
    }
    if (elapsed_ms < kGrokiWakeOpenEndMs) {
        return GrokiWakePhase::Opening;
    }
    if (elapsed_ms < kGrokiWakeBlinkEndMs) {
        return GrokiWakePhase::Blink;
    }
    if (elapsed_ms < kGrokiWakeTotalMs) {
        return GrokiWakePhase::Happy;
    }
    return GrokiWakePhase::Done;
}

int GrokiWakeElapsedMs(int64_t now_ms) {
    std::lock_guard<std::mutex> lock(g_lock);
    return ElapsedLocked(now_ms);
}

void GrokiWakeCancel(GrokiWakeCancelReason reason) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_wake.started || g_wake.phase == GrokiWakePhase::Done ||
        g_wake.phase == GrokiWakePhase::Cancelled) {
        return;
    }
    if (reason == GrokiWakeCancelReason::None) {
        reason = GrokiWakeCancelReason::Interaction;
    }
    ApplyCancelLocked(reason);
}

void GrokiWakeYieldDisplay() {
    std::lock_guard<std::mutex> lock(g_lock);
    g_wake.owns_display = false;
}

GrokiWakeFrame GrokiWakeTick(int64_t now_ms, const GrokiWakeGates& gates) {
    std::lock_guard<std::mutex> lock(g_lock);
    GrokiWakeFrame frame = EmptyFrameLocked();
    if (!g_wake.started || g_wake.phase == GrokiWakePhase::Idle) {
        return frame;
    }
    if (g_wake.phase == GrokiWakePhase::Cancelled || g_wake.phase == GrokiWakePhase::Done) {
        frame.finished = true;
        return frame;
    }

    const GrokiWakeCancelReason cancel = CancelFromGatesLocked(gates);
    if (cancel != GrokiWakeCancelReason::None) {
        const bool owned = g_wake.owns_display;
        ApplyCancelLocked(cancel);
        frame.phase = g_wake.phase;
        frame.cancel_reason = g_wake.cancel_reason;
        frame.finished = true;
        if (cancel == GrokiWakeCancelReason::LowBattery && owned) {
            frame.emotion = "sleepy";
            frame.apply_emotion = true;
            g_wake.last_emotion = frame.emotion;
        }
        return frame;
    }

    const int elapsed_ms = ElapsedLocked(now_ms);
    g_wake.phase = GrokiWakePhaseAtElapsed(elapsed_ms);
    frame.phase = g_wake.phase;
    frame.cancel_reason = GrokiWakeCancelReason::None;

    const char* emotion = GrokiWakeEmotionForPhase(g_wake.phase);
    if (g_wake.owns_display && EmotionChangedLocked(emotion)) {
        frame.emotion = emotion;
        frame.apply_emotion = emotion != nullptr;
        g_wake.last_emotion = emotion;
    }

    if (!g_wake.greeting_requested && !g_wake.greeting_given_up && EyesHaveOpened(elapsed_ms)) {
        if (GrokiWakeGreetingAllowed(gates)) {
            g_wake.greeting_requested = true;
            frame.request_greeting = true;
        } else if (g_wake.phase == GrokiWakePhase::Done) {
            g_wake.greeting_given_up = true;
        }
    }

    if (g_wake.phase == GrokiWakePhase::Done) {
        g_wake.owns_display = false;
        frame.finished = true;
    }
    return frame;
}

bool GrokiWakeActive() {
    std::lock_guard<std::mutex> lock(g_lock);
    return ActiveLocked();
}

bool GrokiWakeOwnsDisplay() {
    std::lock_guard<std::mutex> lock(g_lock);
    return g_wake.owns_display && ActiveLocked();
}

GrokiWakePhase GrokiWakePhaseNow() {
    std::lock_guard<std::mutex> lock(g_lock);
    return g_wake.phase;
}

GrokiWakeCancelReason GrokiWakeCancelReasonNow() {
    std::lock_guard<std::mutex> lock(g_lock);
    return g_wake.cancel_reason;
}

bool SafeToApplyEmotionLocked(const GrokiWakeFrame& frame) {
    if (!frame.apply_emotion || frame.emotion == nullptr) {
        return false;
    }
    if (frame.cancel_reason == GrokiWakeCancelReason::LowBattery) {
        return g_wake.phase == GrokiWakePhase::Cancelled &&
               g_wake.cancel_reason == GrokiWakeCancelReason::LowBattery;
    }
    if (g_wake.phase == GrokiWakePhase::Cancelled) {
        return false;
    }
    if (frame.phase == GrokiWakePhase::Done) {
        return g_wake.phase == GrokiWakePhase::Done;
    }
    return g_wake.owns_display && ActiveLocked();
}

bool SafeToGreetLocked(const GrokiWakeFrame& frame) {
    if (!frame.request_greeting) {
        return false;
    }
    if (g_wake.phase == GrokiWakePhase::Cancelled ||
        g_wake.cancel_reason != GrokiWakeCancelReason::None) {
        return false;
    }
    return g_wake.greeting_requested && !g_wake.greeting_given_up &&
           (ActiveLocked() || g_wake.phase == GrokiWakePhase::Done);
}

bool GrokiWakeSafeToApplyEmotion(const GrokiWakeFrame& frame) {
    std::lock_guard<std::mutex> lock(g_lock);
    return SafeToApplyEmotionLocked(frame);
}

bool GrokiWakeSafeToGreet(const GrokiWakeFrame& frame) {
    std::lock_guard<std::mutex> lock(g_lock);
    return SafeToGreetLocked(frame);
}

bool GrokiWakeCommitEmotion(const GrokiWakeFrame& frame, void (*apply)(const char* emotion, void* user),
                            void* user) {
    if (apply == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_lock);
    if (!SafeToApplyEmotionLocked(frame)) {
        return false;
    }
    apply(frame.emotion, user);
    return true;
}

bool GrokiWakeCommitGreet(const GrokiWakeFrame& frame, void (*greet)(void* user), void* user) {
    if (greet == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_lock);
    if (!SafeToGreetLocked(frame)) {
        return false;
    }
    greet(user);
    g_wake.greeting_given_up = true;
    return true;
}
