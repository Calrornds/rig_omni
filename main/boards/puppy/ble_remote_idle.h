#pragma once

#include <stdint.h>

constexpr int64_t kBleRemoteIdleMs = 120000;

void BleRemoteIdleReset();
void BleRemoteIdleEnable(int64_t now_ms);
void BleRemoteIdleNoteUse(int64_t now_ms);
void BleRemoteIdleDisable();
bool BleRemoteIdleEnabled();
bool BleRemoteIdleExpired(int64_t now_ms);
