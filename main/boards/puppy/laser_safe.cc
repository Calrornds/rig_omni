#include "laser_safe.h"

#include <cstring>

#ifdef ESP_PLATFORM
#include "board_config.h"

#include <atomic>
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#endif

bool LaserSafeParsePattern(const char* name, LaserBlinkSpec* out) {
    if (name == nullptr || out == nullptr || name[0] == '\0') {
        return false;
    }
    if (std::strcmp(name, "saludo") == 0) {
        *out = LaserBlinkSpec{2, 250, 200};
        return true;
    }
    if (std::strcmp(name, "alerta") == 0) {
        *out = LaserBlinkSpec{4, 200, 200};
        return true;
    }
    if (std::strcmp(name, "latido") == 0) {
        *out = LaserBlinkSpec{3, 600, 400};
        return true;
    }
    if (std::strcmp(name, "celebracion") == 0) {
        *out = LaserBlinkSpec{5, 300, 150};
        return true;
    }
    return false;
}

int LaserSafeBlinkTotalMs(int times, int on_ms, int off_ms) {
    if (times <= 0 || on_ms < 0 || off_ms < 0) {
        return -1;
    }
    return times * (on_ms + off_ms);
}

bool LaserSafeBlinkOk(int times, int on_ms, int off_ms) {
    if (times < kLaserBlinkTimesMin || times > kLaserBlinkTimesMax) {
        return false;
    }
    if (on_ms < kLaserBlinkOnMinMs || on_ms > kLaserBlinkOnMaxMs) {
        return false;
    }
    if (off_ms < kLaserBlinkOffMinMs || off_ms > kLaserBlinkOffMaxMs) {
        return false;
    }
    int total = LaserSafeBlinkTotalMs(times, on_ms, off_ms);
    return total > 0 && total <= kLaserBlinkMaxTotalMs;
}

bool LaserSafeDurationOk(int duration_s) {
    return duration_s >= 0 && duration_s <= kLaserDurationMaxS;
}

bool LaserSafeMode2Allowed(int64_t now_ms, int64_t last_mode2_ms) {
    if (last_mode2_ms < 0) {
        return true;
    }
    return (now_ms - last_mode2_ms) >= kLaserMode2CooldownMs;
}

#ifdef ESP_PLATFORM

namespace {

const char* TAG = "LASER";

enum class LaserCmd : int {
    Idle = 0,
    Mode2 = 1,
    Pattern = 2,
};

std::atomic<uint32_t> g_gen{0};
std::atomic<int> g_level{0};
std::atomic<int> g_cmd{static_cast<int>(LaserCmd::Idle)};
std::atomic<int> g_times{0};
std::atomic<int> g_on_ms{0};
std::atomic<int> g_off_ms{0};
std::atomic<uint32_t> g_watch_gen{0};

TaskHandle_t g_task = nullptr;
esp_timer_handle_t g_watchdog = nullptr;
SemaphoreHandle_t g_lock = nullptr;
int64_t g_last_mode2_ms = -1;
bool g_ready = false;

int64_t NowMs() {
    return esp_timer_get_time() / 1000;
}

void WriteLevel(int on) {
    int level = on ? 1 : 0;
    gpio_set_level(LASER_GPIO, level);
    g_level.store(level);
}

void WriteIfGen(uint32_t gen, int on) {
    if (g_gen.load() == gen) {
        WriteLevel(on);
    }
}

void StopWatchdog() {
    if (g_watchdog != nullptr) {
        esp_timer_stop(g_watchdog);
    }
}

void NotifyWorker() {
    if (g_task != nullptr) {
        xTaskNotifyGive(g_task);
    }
}

void CancelWork() {
    g_gen.fetch_add(1);
    g_cmd.store(static_cast<int>(LaserCmd::Idle));
    StopWatchdog();
    NotifyWorker();
}

bool WaitMs(uint32_t gen, int ms) {
    int64_t deadline = NowMs() + ms;
    while (NowMs() < deadline) {
        if (g_gen.load() != gen) {
            return false;
        }
        int64_t left = deadline - NowMs();
        if (left <= 0) {
            break;
        }
        int slice = left > 20 ? 20 : static_cast<int>(left);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(slice));
    }
    return g_gen.load() == gen;
}

void RunPattern(uint32_t gen, int times, int on_ms, int off_ms) {
    for (int i = 0; i < times; ++i) {
        if (g_gen.load() != gen) {
            break;
        }
        WriteIfGen(gen, 1);
        if (!WaitMs(gen, on_ms)) {
            break;
        }
        WriteIfGen(gen, 0);
        if (!WaitMs(gen, off_ms)) {
            break;
        }
    }
    WriteIfGen(gen, 0);
}

void Worker(void*) {
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        uint32_t gen = g_gen.load();
        LaserCmd cmd = static_cast<LaserCmd>(g_cmd.load());
        if (cmd == LaserCmd::Mode2) {
            WriteIfGen(gen, 0);
            if (WaitMs(gen, kLaserModePulseOffMs) && g_gen.load() == gen) {
                WriteIfGen(gen, 1);
            } else {
                WriteIfGen(gen, 0);
            }
        } else if (cmd == LaserCmd::Pattern) {
            RunPattern(gen, g_times.load(), g_on_ms.load(), g_off_ms.load());
        }
        if (g_gen.load() == gen) {
            g_cmd.store(static_cast<int>(LaserCmd::Idle));
        }
    }
}

void OnWatchdog(void*) {
    uint32_t armed = g_watch_gen.load();
    if (g_gen.load() != armed) {
        return;
    }
    ESP_LOGI(TAG, "duration watchdog: GPIO %d = 0", LASER_GPIO);
    LaserSafeForceOff();
}

void EnsureReady() {
    if (g_ready) {
        return;
    }
    LaserSafeInit();
}

}  // namespace

void LaserSafeInit() {
    if (g_ready) {
        WriteLevel(0);
        return;
    }
    g_lock = xSemaphoreCreateMutex();
    esp_timer_create_args_t args = {};
    args.callback = &OnWatchdog;
    args.arg = nullptr;
    args.dispatch_method = ESP_TIMER_TASK;
    args.name = "laser_watchdog";
    ESP_ERROR_CHECK(esp_timer_create(&args, &g_watchdog));
    xTaskCreate(Worker, "laser_safe", 3072, nullptr, 5, &g_task);
    g_ready = true;
    LaserSafeForceOff();
    ESP_LOGI(TAG, "laser GPIO %d starts at 0", LASER_GPIO);
}

void LaserSafeForceOff() {
    if (g_lock != nullptr) {
        xSemaphoreTake(g_lock, portMAX_DELAY);
    }
    CancelWork();
    WriteLevel(0);
    if (g_lock != nullptr) {
        xSemaphoreGive(g_lock);
    }
}

void LaserSafeSetLevel(int on) {
    EnsureReady();
    if (!on) {
        LaserSafeForceOff();
        return;
    }
    if (g_lock != nullptr) {
        xSemaphoreTake(g_lock, portMAX_DELAY);
    }
    CancelWork();
    WriteLevel(1);
    if (g_lock != nullptr) {
        xSemaphoreGive(g_lock);
    }
}

int LaserSafeLevel() {
    return g_level.load();
}

const char* LaserSafeControl(int mode, int duration_s, const char* pattern) {
    EnsureReady();
    if (mode < 0 || mode > 2) {
        return "Invalid laser mode";
    }
    if (!LaserSafeDurationOk(duration_s)) {
        return "duration_s must be 0..300";
    }

    const bool has_pattern = pattern != nullptr && pattern[0] != '\0';
    LaserBlinkSpec spec{};
    if (has_pattern && mode != 0 && !LaserSafeParsePattern(pattern, &spec)) {
        return "Unknown laser pattern";
    }
    if (has_pattern && mode != 0 && !LaserSafeBlinkOk(spec.times, spec.on_ms, spec.off_ms)) {
        return "Laser pattern exceeds safe limits";
    }

    if (g_lock != nullptr) {
        xSemaphoreTake(g_lock, portMAX_DELAY);
    }

    if (mode == 0) {
        CancelWork();
        WriteLevel(0);
        if (g_lock != nullptr) {
            xSemaphoreGive(g_lock);
        }
        return nullptr;
    }

    if (has_pattern) {
        CancelWork();
        g_times.store(spec.times);
        g_on_ms.store(spec.on_ms);
        g_off_ms.store(spec.off_ms);
        g_cmd.store(static_cast<int>(LaserCmd::Pattern));
        NotifyWorker();
        if (g_lock != nullptr) {
            xSemaphoreGive(g_lock);
        }
        return nullptr;
    }

    if (mode == 1) {
        CancelWork();
        WriteLevel(1);
        if (duration_s > 0 && g_watchdog != nullptr) {
            g_watch_gen.store(g_gen.load());
            ESP_ERROR_CHECK(esp_timer_start_once(g_watchdog, static_cast<uint64_t>(duration_s) * 1000000ULL));
        }
        if (g_lock != nullptr) {
            xSemaphoreGive(g_lock);
        }
        return nullptr;
    }

    int64_t now_ms = NowMs();
    if (!LaserSafeMode2Allowed(now_ms, g_last_mode2_ms)) {
        if (g_lock != nullptr) {
            xSemaphoreGive(g_lock);
        }
        return "Wait 1000 ms between laser mode 2 calls";
    }
    g_last_mode2_ms = now_ms;
    CancelWork();
    WriteLevel(0);
    g_cmd.store(static_cast<int>(LaserCmd::Mode2));
    NotifyWorker();
    if (g_lock != nullptr) {
        xSemaphoreGive(g_lock);
    }
    return nullptr;
}

#else

void LaserSafeInit() {}
void LaserSafeForceOff() {}
void LaserSafeSetLevel(int) {}
int LaserSafeLevel() { return 0; }
const char* LaserSafeControl(int, int, const char*) { return nullptr; }

#endif
