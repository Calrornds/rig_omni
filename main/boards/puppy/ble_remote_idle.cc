#include "ble_remote_idle.h"

namespace {

bool g_enabled = false;
int64_t g_last_use_ms = 0;

}  // namespace

void BleRemoteIdleReset() {
    g_enabled = false;
    g_last_use_ms = 0;
}

void BleRemoteIdleEnable(int64_t now_ms) {
    g_enabled = true;
    g_last_use_ms = now_ms;
}

void BleRemoteIdleNoteUse(int64_t now_ms) {
    if (!g_enabled) {
        return;
    }
    g_last_use_ms = now_ms;
}

void BleRemoteIdleDisable() {
    g_enabled = false;
}

bool BleRemoteIdleEnabled() {
    return g_enabled;
}

bool BleRemoteIdleExpired(int64_t now_ms) {
    if (!g_enabled) {
        return false;
    }
    return (now_ms - g_last_use_ms) >= kBleRemoteIdleMs;
}
