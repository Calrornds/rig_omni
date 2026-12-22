#pragma once

#include <stdint.h>

constexpr int kGrokiWakeMinMs = 1500;
constexpr int kGrokiWakeMaxMs = 2500;
constexpr int kGrokiWakeTotalMs = 2000;
constexpr int kGrokiWakeSleepEndMs = 550;
constexpr int kGrokiWakeOpenEndMs = 1200;
constexpr int kGrokiWakeBlinkEndMs = 1550;
constexpr int kGrokiWakeLowBatteryPercent = 15;
constexpr int kGrokiWakeTickMs = 50;

enum class GrokiWakePhase : int {
    Idle = 0,
    Sleeping = 1,
    Opening = 2,
    Blink = 3,
    Happy = 4,
    Done = 5,
    Cancelled = 6,
};

enum class GrokiWakeCancelReason : int {
    None = 0,
    Stop = 1,
    Interaction = 2,
    LowBattery = 3,
    Calibration = 4,
};

struct GrokiWakeGates {
    bool battery_known;
    int battery_percent;
    bool emergency_stop;
    bool calibration_or_safe;
    bool interaction;
    bool servos_ready;
    bool audio_ready;
};

struct GrokiWakeFrame {
    GrokiWakePhase phase;
    GrokiWakeCancelReason cancel_reason;
    const char* emotion;
    bool apply_emotion;
    bool request_greeting;
    bool finished;
};

void GrokiWakeReset();
void GrokiWakeStart(int64_t now_ms);
GrokiWakeFrame GrokiWakeTick(int64_t now_ms, const GrokiWakeGates& gates);
void GrokiWakeCancel(GrokiWakeCancelReason reason);
void GrokiWakeYieldDisplay();
bool GrokiWakeActive();
bool GrokiWakeOwnsDisplay();
GrokiWakePhase GrokiWakePhaseNow();
GrokiWakeCancelReason GrokiWakeCancelReasonNow();
int GrokiWakeElapsedMs(int64_t now_ms);
bool GrokiWakeGreetingAllowed(const GrokiWakeGates& gates);
bool GrokiWakeLowBattery(const GrokiWakeGates& gates);
const char* GrokiWakeEmotionForPhase(GrokiWakePhase phase);
GrokiWakePhase GrokiWakePhaseAtElapsed(int elapsed_ms);
bool GrokiWakeSafeToApplyEmotion(const GrokiWakeFrame& frame);
bool GrokiWakeSafeToGreet(const GrokiWakeFrame& frame);
bool GrokiWakeCommitEmotion(const GrokiWakeFrame& frame, void (*apply)(const char* emotion, void* user),
                            void* user);
bool GrokiWakeCommitGreet(const GrokiWakeFrame& frame, void (*greet)(void* user), void* user);
