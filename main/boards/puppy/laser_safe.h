#pragma once

#include <stdint.h>

constexpr int kLaserModePulseOffMs = 50;
constexpr int kLaserMode2CooldownMs = 1000;
constexpr int kLaserDurationMaxS = 300;
constexpr int kLaserBlinkTimesMin = 1;
constexpr int kLaserBlinkTimesMax = 10;
constexpr int kLaserBlinkOnMinMs = 150;
constexpr int kLaserBlinkOnMaxMs = 1500;
constexpr int kLaserBlinkOffMinMs = 150;
constexpr int kLaserBlinkOffMaxMs = 1500;
constexpr int kLaserBlinkMaxTotalMs = 15000;

struct LaserBlinkSpec {
    int times;
    int on_ms;
    int off_ms;
};

bool LaserSafeParsePattern(const char* name, LaserBlinkSpec* out);
bool LaserSafeBlinkOk(int times, int on_ms, int off_ms);
int LaserSafeBlinkTotalMs(int times, int on_ms, int off_ms);
bool LaserSafeDurationOk(int duration_s);
bool LaserSafeMode2Allowed(int64_t now_ms, int64_t last_mode2_ms);

void LaserSafeInit();
void LaserSafeForceOff();
void LaserSafeSetLevel(int on);
int LaserSafeLevel();
const char* LaserSafeControl(int mode, int duration_s, const char* pattern);
