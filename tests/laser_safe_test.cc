#include "laser_safe.h"

#include <atomic>
#include <chrono>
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

}  // namespace

int main() {
    std::cout << std::unitbuf;

    LaserBlinkSpec spec{};
    Expect(LaserSafeParsePattern("saludo", &spec) && spec.times == 2 && spec.on_ms == 250 && spec.off_ms == 200,
           "saludo");
    Expect(LaserSafeParsePattern("alerta", &spec) && spec.times == 4 && spec.on_ms == 200 && spec.off_ms == 200,
           "alerta");
    Expect(LaserSafeParsePattern("latido", &spec) && spec.times == 3 && spec.on_ms == 600 && spec.off_ms == 400,
           "latido");
    Expect(LaserSafeParsePattern("celebracion", &spec) && spec.times == 5 && spec.on_ms == 300 && spec.off_ms == 150,
           "celebracion");
    Expect(!LaserSafeParsePattern("otro", &spec), "unknown pattern");
    Expect(!LaserSafeParsePattern("", &spec), "empty pattern");
    Expect(!LaserSafeParsePattern(nullptr, &spec), "null pattern");

    Expect(LaserSafeBlinkOk(2, 250, 200), "saludo limits");
    Expect(LaserSafeBlinkOk(4, 200, 200), "alerta limits");
    Expect(LaserSafeBlinkOk(3, 600, 400), "latido limits");
    Expect(LaserSafeBlinkOk(5, 300, 150), "celebracion limits");
    Expect(LaserSafeBlinkOk(1, 150, 150), "blink min");
    Expect(LaserSafeBlinkOk(5, 1500, 1500), "blink 15s");
    Expect(!LaserSafeBlinkOk(0, 200, 200), "times 0");
    Expect(!LaserSafeBlinkOk(11, 200, 200), "times 11");
    Expect(!LaserSafeBlinkOk(2, 149, 200), "on short");
    Expect(!LaserSafeBlinkOk(2, 1501, 200), "on long");
    Expect(!LaserSafeBlinkOk(2, 200, 149), "off short");
    Expect(!LaserSafeBlinkOk(2, 200, 1501), "off long");
    Expect(!LaserSafeBlinkOk(10, 1500, 1500), "over 15s");
    Expect(LaserSafeBlinkTotalMs(5, 1500, 1500) == 15000, "total 15s");

    Expect(LaserSafeDurationOk(0), "duration 0");
    Expect(LaserSafeDurationOk(300), "duration 300");
    Expect(!LaserSafeDurationOk(-1), "duration neg");
    Expect(!LaserSafeDurationOk(301), "duration 301");

    Expect(kLaserModePulseOffMs == 50, "pulse 50");
    Expect(LaserSafeMode2Allowed(0, -1), "mode2 first");
    Expect(!LaserSafeMode2Allowed(999, 0), "mode2 cooldown");
    Expect(LaserSafeMode2Allowed(1000, 0), "mode2 ready");

    LaserSafeInit();
    Expect(LaserSafeControl(1, 0, "saludo") == nullptr, "pattern starts");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    Expect(LaserSafeLevel() == 1, "pattern turns laser on");
    Expect(LaserSafeControl(2, 0, "saludo") == nullptr, "mode 2 with pattern applies mode 2");
    Expect(LaserSafeLevel() == 0, "mode 2 starts with the effect cut");
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    Expect(LaserSafeLevel() == 1, "mode 2 restores the effect");

    Expect(LaserSafeControl(1, 0, "latido") == nullptr, "pattern before rejected mode 2");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const int before_reject = LaserSafeLevel();
    Expect(LaserSafeControl(2, 0, nullptr) != nullptr, "mode 2 cooldown rejects");
    Expect(LaserSafeLevel() == before_reject, "rejected mode 2 leaves the active pattern");

    LaserSafeForceOff();
    Expect(LaserSafeControl(1, 1, "saludo") == nullptr, "pattern accepts duration_s");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    Expect(LaserSafeLevel() == 1, "timed pattern starts on");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    Expect(LaserSafeLevel() == 0, "duration_s stops a pattern");

    LaserSafeForceOff();
    Expect(LaserSafeControl(1, 0, "saludo") == nullptr, "pattern for worker finish");
    std::this_thread::sleep_for(std::chrono::milliseconds(950));
    LaserSafeSetLevel(1);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    Expect(LaserSafeLevel() == 1, "command after worker finish is kept");

    std::atomic<int> races{0};
    std::thread worker_race([&]() {
        for (int i = 0; i < 20; ++i) {
            LaserSafeControl(1, 0, "saludo");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            LaserSafeSetLevel(1);
            if (LaserSafeLevel() == 1) {
                races.fetch_add(1);
            }
            LaserSafeForceOff();
        }
    });
    worker_race.join();
    Expect(races.load() == 20, "worker finish does not drop a new command");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
