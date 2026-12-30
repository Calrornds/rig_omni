#include "board.h"
#include "display.h"
#include "motor.h"

#include <string>

Motor motor[MOTOR_NUM] = {};
uint16_t zero_buffer_default[MOTOR_NUM] = {2400, 600, 2400, 600, 1500};

namespace {
std::string g_notification;
Display g_display;
Board g_board;
}

void Display::ShowNotification(const char* notification, int duration_ms) {
    (void)duration_ms;
    g_notification = notification == nullptr ? "" : notification;
}

const char* HostLastNotification() { return g_notification.c_str(); }

void HostClearNotification() { g_notification.clear(); }

Board& Board::GetInstance() { return g_board; }

Display* Board::GetDisplay() { return &g_display; }
