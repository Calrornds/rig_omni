#include "laser_safe.h"

#include <cstring>
#include <iostream>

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

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
