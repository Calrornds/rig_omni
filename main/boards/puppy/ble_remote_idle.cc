#include "ble_remote_idle.h"

#include <atomic>

namespace {

std::atomic<bool> g_enabled{false};
std::atomic<int64_t> g_last_use_ms{0};

}  // namespace

void BleRemoteIdleReset() {
    g_enabled.store(false, std::memory_order_release);
    g_last_use_ms.store(0, std::memory_order_release);
}

void BleRemoteIdleEnable(int64_t now_ms) {
    g_last_use_ms.store(now_ms, std::memory_order_release);
    g_enabled.store(true, std::memory_order_release);
}

void BleRemoteIdleNoteUse(int64_t now_ms) {
    if (!g_enabled.load(std::memory_order_acquire)) {
        return;
    }
    g_last_use_ms.store(now_ms, std::memory_order_release);
}

void BleRemoteIdleDisable() {
    g_enabled.store(false, std::memory_order_release);
}

bool BleRemoteIdleEnabled() {
    return g_enabled.load(std::memory_order_acquire);
}

bool BleRemoteIdleExpired(int64_t now_ms) {
    if (!g_enabled.load(std::memory_order_acquire)) {
        return false;
    }
    return (now_ms - g_last_use_ms.load(std::memory_order_acquire)) >= kBleRemoteIdleMs;
}
