#pragma once

#include "motor.h"

#define FLASH_ZERO_POS_ADDR 0xFFF000

void InitZeroPos();
bool WriteZeroPos();
bool ReadZeroPos();
