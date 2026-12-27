#include "groki_wake.h"

#include <atomic>
#include <cstring>
#include <iostream>
#include <thread>

namespace {

int failures = 0;

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

GrokiWakeGates ReadyGates() {
    GrokiWakeGates gates{};
    gates.battery_known = true;
    gates.battery_percent = 80;
    gates.emergency_stop = false;
    gates.calibration_or_safe = false;
    gates.interaction = false;
    gates.servos_ready = true;
    gates.audio_ready = true;
    return gates;
}

GrokiWakeGates InitGates() {
    GrokiWakeGates gates = ReadyGates();
    gates.servos_ready = false;
    gates.audio_ready = false;
    gates.battery_known = false;
    gates.battery_percent = 0;
    return gates;
}

bool EmotionIs(const GrokiWakeFrame& frame, const char* name) {
    return frame.apply_emotion && frame.emotion != nullptr && std::strcmp(frame.emotion, name) == 0;
}

}  // namespace

int main() {
    std::cout << std::unitbuf;

    Expect(kGrokiWakeTotalMs >= kGrokiWakeMinMs && kGrokiWakeTotalMs <= kGrokiWakeMaxMs, "duration in 1.5-2.5s");
    Expect(kGrokiWakeSleepEndMs < kGrokiWakeOpenEndMs, "sleep before open");
    Expect(kGrokiWakeOpenEndMs < kGrokiWakeBlinkEndMs, "open before blink");
    Expect(kGrokiWakeBlinkEndMs < kGrokiWakeTotalMs, "blink before done");

    Expect(GrokiWakePhaseAtElapsed(0) == GrokiWakePhase::Sleeping, "t0 sleeping");
    Expect(GrokiWakePhaseAtElapsed(kGrokiWakeSleepEndMs - 1) == GrokiWakePhase::Sleeping, "sleep holds");
    Expect(GrokiWakePhaseAtElapsed(kGrokiWakeSleepEndMs) == GrokiWakePhase::Opening, "opens at sleep end");
    Expect(GrokiWakePhaseAtElapsed(kGrokiWakeOpenEndMs) == GrokiWakePhase::Blink, "blink after open");
    Expect(GrokiWakePhaseAtElapsed(kGrokiWakeBlinkEndMs) == GrokiWakePhase::Happy, "happy after blink");
    Expect(GrokiWakePhaseAtElapsed(kGrokiWakeTotalMs) == GrokiWakePhase::Done, "done at total");
    Expect(std::strcmp(GrokiWakeEmotionForPhase(GrokiWakePhase::Sleeping), "sleepy") == 0, "sleepy emotion");
    Expect(std::strcmp(GrokiWakeEmotionForPhase(GrokiWakePhase::Opening), "relaxed") == 0, "opening emotion");
    Expect(std::strcmp(GrokiWakeEmotionForPhase(GrokiWakePhase::Blink), "winking") == 0, "blink emotion");
    Expect(std::strcmp(GrokiWakeEmotionForPhase(GrokiWakePhase::Happy), "happy") == 0, "happy emotion");
    Expect(std::strcmp(GrokiWakeEmotionForPhase(GrokiWakePhase::Done), "neutral") == 0, "idle emotion");

    GrokiWakeReset();
    Expect(!GrokiWakeActive(), "reset idle");
    GrokiWakeStart(1000);
    Expect(GrokiWakeActive() && GrokiWakeOwnsDisplay(), "start owns display");
    Expect(GrokiWakePhaseNow() == GrokiWakePhase::Sleeping, "start sleeping");

    GrokiWakeGates ready = ReadyGates();
    GrokiWakeFrame frame = GrokiWakeTick(1000, ready);
    Expect(frame.phase == GrokiWakePhase::Sleeping && EmotionIs(frame, "sleepy"), "first tick sleepy");
    Expect(!frame.request_greeting, "no greeting while asleep");

    frame = GrokiWakeTick(1000 + kGrokiWakeSleepEndMs, ready);
    Expect(frame.phase == GrokiWakePhase::Opening && EmotionIs(frame, "relaxed"), "opening relaxed");
    Expect(!frame.request_greeting, "no greeting while opening");

    frame = GrokiWakeTick(1000 + kGrokiWakeOpenEndMs, ready);
    Expect(frame.phase == GrokiWakePhase::Blink && EmotionIs(frame, "winking"), "blink winking");
    Expect(frame.request_greeting, "greeting after eyes open");

    frame = GrokiWakeTick(1000 + kGrokiWakeOpenEndMs + 10, ready);
    Expect(!frame.request_greeting, "greeting only once");

    frame = GrokiWakeTick(1000 + kGrokiWakeBlinkEndMs, ready);
    Expect(frame.phase == GrokiWakePhase::Happy && EmotionIs(frame, "happy"), "happy expression");

    frame = GrokiWakeTick(1000 + kGrokiWakeTotalMs, ready);
    Expect(frame.phase == GrokiWakePhase::Done && EmotionIs(frame, "neutral"), "done goes idle");
    Expect(frame.finished && !GrokiWakeActive() && !GrokiWakeOwnsDisplay(), "done releases display");
    Expect(GrokiWakeElapsedMs(1000 + kGrokiWakeTotalMs) == kGrokiWakeTotalMs, "elapsed total");

    GrokiWakeStart(0);
    GrokiWakeGates init = InitGates();
    frame = GrokiWakeTick(0, init);
    Expect(EmotionIs(frame, "sleepy"), "visual starts while init");
    frame = GrokiWakeTick(kGrokiWakeOpenEndMs, init);
    Expect(frame.phase == GrokiWakePhase::Blink && !frame.request_greeting, "skip greeting if not ready");
    frame = GrokiWakeTick(kGrokiWakeTotalMs, init);
    Expect(frame.finished && !frame.request_greeting, "give up greeting if never ready");

    GrokiWakeStart(0);
    init = InitGates();
    GrokiWakeTick(0, init);
    GrokiWakeTick(kGrokiWakeOpenEndMs, init);
    ready = ReadyGates();
    frame = GrokiWakeTick(kGrokiWakeOpenEndMs + 20, ready);
    Expect(frame.request_greeting, "greeting when servos and audio become ready");

    GrokiWakeStart(0);
    GrokiWakeGates low = ReadyGates();
    low.battery_percent = 14;
    frame = GrokiWakeTick(0, low);
    Expect(frame.phase == GrokiWakePhase::Cancelled, "low battery cancels");
    Expect(frame.cancel_reason == GrokiWakeCancelReason::LowBattery, "low battery reason");
    Expect(EmotionIs(frame, "sleepy") && !frame.request_greeting, "low battery stays sleepy");
    Expect(!GrokiWakeGreetingAllowed(low), "low battery blocks greeting");

    GrokiWakeStart(0);
    GrokiWakeGates unknown = ReadyGates();
    unknown.battery_known = false;
    unknown.battery_percent = 0;
    frame = GrokiWakeTick(0, unknown);
    Expect(frame.phase == GrokiWakePhase::Sleeping, "unknown battery does not cancel");
    Expect(!GrokiWakeGreetingAllowed(unknown), "unknown battery blocks greeting");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    GrokiWakeGates stop = ReadyGates();
    stop.emergency_stop = true;
    frame = GrokiWakeTick(200, stop);
    Expect(frame.phase == GrokiWakePhase::Cancelled && frame.cancel_reason == GrokiWakeCancelReason::Stop,
           "stop cancels immediately");
    Expect(!frame.apply_emotion && !frame.request_greeting, "stop skips greeting");
    frame = GrokiWakeTick(400, ReadyGates());
    Expect(frame.phase == GrokiWakePhase::Cancelled && frame.finished, "stop stays cancelled");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    GrokiWakeGates tap = ReadyGates();
    tap.interaction = true;
    frame = GrokiWakeTick(80, tap);
    Expect(frame.cancel_reason == GrokiWakeCancelReason::Interaction, "interaction cancels");

    GrokiWakeStart(0);
    GrokiWakeCancel(GrokiWakeCancelReason::Stop);
    Expect(GrokiWakePhaseNow() == GrokiWakePhase::Cancelled, "explicit stop cancel");
    Expect(!GrokiWakeActive(), "cancel clears active");

    GrokiWakeStart(0);
    GrokiWakeGates cal = ReadyGates();
    cal.calibration_or_safe = true;
    frame = GrokiWakeTick(10, cal);
    Expect(frame.cancel_reason == GrokiWakeCancelReason::Calibration, "calibration cancels");
    Expect(!GrokiWakeGreetingAllowed(cal), "calibration blocks greeting");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    GrokiWakeYieldDisplay();
    Expect(!GrokiWakeOwnsDisplay() && GrokiWakeActive(), "yield keeps sequence");
    frame = GrokiWakeTick(kGrokiWakeSleepEndMs, ReadyGates());
    Expect(frame.phase == GrokiWakePhase::Opening && !frame.apply_emotion, "yield skips emotion");
    frame = GrokiWakeTick(kGrokiWakeOpenEndMs, ReadyGates());
    Expect(frame.request_greeting, "yield still allows greeting");

    GrokiWakeGates no_audio = ReadyGates();
    no_audio.audio_ready = false;
    Expect(!GrokiWakeGreetingAllowed(no_audio), "audio not ready");
    GrokiWakeGates no_servo = ReadyGates();
    no_servo.servos_ready = false;
    Expect(!GrokiWakeGreetingAllowed(no_servo), "servos not ready");
    Expect(GrokiWakeGreetingAllowed(ReadyGates()), "ready greeting allowed");
    Expect(GrokiWakeLowBattery(unknown), "unknown battery is low");
    Expect(GrokiWakeLowBattery(low), "14 percent is low");
    GrokiWakeGates edge = ReadyGates();
    edge.battery_percent = 15;
    Expect(!GrokiWakeLowBattery(edge), "15 percent is not low");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    GrokiWakeYieldDisplay();
    low = ReadyGates();
    low.battery_percent = 10;
    frame = GrokiWakeTick(40, low);
    Expect(frame.cancel_reason == GrokiWakeCancelReason::LowBattery, "yielded low battery cancels");
    Expect(!frame.apply_emotion, "yielded low battery does not paint sleepy");
    Expect(!GrokiWakeSafeToApplyEmotion(frame), "yielded low battery is not safe to apply");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    cal = ReadyGates();
    cal.calibration_or_safe = true;
    frame = GrokiWakeTick(20, cal);
    Expect(frame.cancel_reason == GrokiWakeCancelReason::Calibration, "calibration cancel reason");
    Expect(!frame.apply_emotion && frame.emotion == nullptr, "calibration cancel does not paint sleepy");
    Expect(!GrokiWakeSafeToApplyEmotion(frame), "calibration emotion is left alone");

    GrokiWakeStart(0);
    frame = GrokiWakeTick(0, ReadyGates());
    Expect(GrokiWakeSafeToApplyEmotion(frame), "sleepy is safe while owned");
    GrokiWakeCancel(GrokiWakeCancelReason::Stop);
    Expect(!GrokiWakeSafeToApplyEmotion(frame), "stop after tick blocks emotion apply");

    GrokiWakeStart(0);
    GrokiWakeTick(0, InitGates());
    frame = GrokiWakeTick(kGrokiWakeOpenEndMs, ReadyGates());
    Expect(frame.request_greeting && GrokiWakeSafeToGreet(frame), "greeting safe before cancel");
    GrokiWakeCancel(GrokiWakeCancelReason::Interaction);
    Expect(!GrokiWakeSafeToGreet(frame), "interaction after tick blocks greeting");

    GrokiWakeStart(0);
    GrokiWakeTick(0, ReadyGates());
    frame = GrokiWakeTick(kGrokiWakeOpenEndMs, ReadyGates());
    int greet_calls = 0;
    Expect(GrokiWakeCommitGreet(frame, [](void* user) { *static_cast<int*>(user) += 1; }, &greet_calls),
           "first greet commit");
    Expect(greet_calls == 1, "greet ran once");
    Expect(!GrokiWakeCommitGreet(frame, [](void* user) { *static_cast<int*>(user) += 1; }, &greet_calls),
           "second greet commit refused");
    Expect(greet_calls == 1, "greet stays once");

    GrokiWakeStart(0);
    frame = GrokiWakeTick(0, ReadyGates());
    GrokiWakeCancel(GrokiWakeCancelReason::Calibration);
    const char* applied = nullptr;
    Expect(!GrokiWakeCommitEmotion(
               frame, [](const char* emotion, void* user) { *static_cast<const char**>(user) = emotion; },
               &applied),
           "calibration cancel blocks emotion commit");
    Expect(applied == nullptr, "calibration commit did not overwrite");

    GrokiWakeStart(0);
    std::atomic<int> greet_races{0};
    std::atomic<int> ticks{0};
    auto worker = [&]() {
        GrokiWakeGates gates = ReadyGates();
        for (int i = 0; i < 40; ++i) {
            GrokiWakeFrame raced = GrokiWakeTick(kGrokiWakeOpenEndMs + i, gates);
            ticks.fetch_add(1);
            if (raced.request_greeting) {
                greet_races.fetch_add(1);
            }
        }
    };
    std::thread a(worker);
    std::thread b(worker);
    a.join();
    b.join();
    Expect(ticks.load() == 80, "concurrent ticks complete");
    Expect(greet_races.load() == 1, "concurrent ticks greet once");
    GrokiWakeCancel(GrokiWakeCancelReason::Stop);
    Expect(!GrokiWakeActive(), "concurrent cancel leaves idle wake");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
