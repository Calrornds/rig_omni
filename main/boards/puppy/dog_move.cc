#include "dog_move.h"

#include <mutex>

namespace {

struct Plan {
    float vx;
    float vyaw;
    int64_t expire_at;
    bool timed;
    bool stopping;
    uint32_t epoch;
};

std::mutex gate;
Plan plan{};

void ClearPlan() {
    plan.vx = 0.0f;
    plan.vyaw = 0.0f;
    plan.expire_at = 0;
    plan.timed = false;
    plan.stopping = false;
}

void WriteAxis(float* axis, float value) {
    if (axis != nullptr) {
        *axis = value;
    }
}

DogMoveSample SampleOf(const Plan& current, bool write_stop) {
    DogMoveSample sample;
    sample.vx = current.vx;
    sample.vyaw = current.vyaw;
    sample.write_stop = write_stop;
    sample.epoch = current.epoch;
    return sample;
}

}  // namespace

DogMoveSample DogMoveCommand(int64_t now_ms, float vx, float vyaw, int time_ms, float* publish_vx,
                             float* publish_vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    plan.epoch += 1;
    plan.stopping = false;
    if (vx == 0.0f && vyaw == 0.0f) {
        ClearPlan();
        WriteAxis(publish_vx, 0.0f);
        WriteAxis(publish_vyaw, 0.0f);
        return SampleOf(plan, false);
    }
    plan.vx = vx;
    plan.vyaw = vyaw;
    if (time_ms > 0) {
        plan.timed = true;
        plan.expire_at = now_ms + static_cast<int64_t>(time_ms);
    } else {
        plan.timed = false;
        plan.expire_at = 0;
    }
    WriteAxis(publish_vx, plan.vx);
    WriteAxis(publish_vyaw, plan.vyaw);
    return SampleOf(plan, false);
}

void DogMoveCancel(float* vx, float* vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    plan.epoch += 1;
    ClearPlan();
    WriteAxis(vx, 0.0f);
    WriteAxis(vyaw, 0.0f);
}

void DogMoveWrite(float* vx, float* vyaw, float new_vx, float new_vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    plan.epoch += 1;
    ClearPlan();
    WriteAxis(vx, new_vx);
    WriteAxis(vyaw, new_vyaw);
}

void DogMoveYield(float* vx, float* vyaw, bool set_vx, float new_vx, bool set_vyaw, float new_vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    const bool live = plan.timed || plan.stopping;
    plan.epoch += 1;
    ClearPlan();
    if (set_vx) {
        WriteAxis(vx, new_vx);
    } else if (live) {
        WriteAxis(vx, 0.0f);
    }
    if (set_vyaw) {
        WriteAxis(vyaw, new_vyaw);
    } else if (live) {
        WriteAxis(vyaw, 0.0f);
    }
}

DogMoveSample DogMoveTick(int64_t now_ms, float* vx, float* vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    if (plan.timed && now_ms >= plan.expire_at) {
        plan.epoch += 1;
        ClearPlan();
        if (vx != nullptr && vyaw != nullptr) {
            *vx = 0.0f;
            *vyaw = 0.0f;
        } else {
            plan.stopping = true;
        }
        return SampleOf(plan, true);
    }
    return SampleOf(plan, false);
}

bool DogMoveWriteStopIfCurrent(uint32_t epoch, float* vx, float* vyaw) {
    std::lock_guard<std::mutex> lock(gate);
    if (plan.epoch != epoch || plan.timed || plan.vx != 0.0f || plan.vyaw != 0.0f) {
        return false;
    }
    WriteAxis(vx, 0.0f);
    WriteAxis(vyaw, 0.0f);
    plan.stopping = false;
    return true;
}
