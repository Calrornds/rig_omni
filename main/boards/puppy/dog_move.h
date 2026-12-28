#ifndef DOG_MOVE_H
#define DOG_MOVE_H

#include <stdint.h>

struct DogMoveSample {
    float vx;
    float vyaw;
    bool write_stop;
    uint32_t epoch;
};

DogMoveSample DogMoveCommand(int64_t now_ms, float vx, float vyaw, int time_ms,
                             float* publish_vx = nullptr, float* publish_vyaw = nullptr);
void DogMoveCancel(float* vx = nullptr, float* vyaw = nullptr);
void DogMoveWrite(float* vx, float* vyaw, float new_vx, float new_vyaw);
void DogMoveYield(float* vx, float* vyaw, bool set_vx, float new_vx, bool set_vyaw, float new_vyaw);
DogMoveSample DogMoveTick(int64_t now_ms, float* vx = nullptr, float* vyaw = nullptr);
bool DogMoveWriteStopIfCurrent(uint32_t epoch, float* vx, float* vyaw);

#endif
