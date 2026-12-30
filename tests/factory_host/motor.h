#pragma once

#include <stddef.h>
#include <stdint.h>

#define MOTOR_NUM 5

typedef struct
{
    uint8_t ID;
    short DesPos;
    float DesSpd;
    short DesTor;
    short FbPos;
    float FbSpd;
    short FbTor;
    short ZeroPos;
    uint8_t Load;
} Motor;

extern Motor motor[MOTOR_NUM];
extern uint16_t zero_buffer_default[MOTOR_NUM];
