#pragma once

#include "board.h"
#include "display.h"
#include "sdkconfig.h"
#if defined(CONFIG_BOARD_TYPE_PUPPY)
#include "groki_wake.h"
#include <cstring>

inline char g_last_display_emotion[24] = "neutral";

inline const char* LastDisplayEmotion() {
    return g_last_display_emotion;
}

inline void RememberDisplayEmotion(const char* emotion) {
    if (emotion == nullptr || emotion[0] == '\0') {
        return;
    }
    std::strncpy(g_last_display_emotion, emotion, sizeof(g_last_display_emotion) - 1);
    g_last_display_emotion[sizeof(g_last_display_emotion) - 1] = '\0';
}
#endif

inline void ApplyDisplayEmotion(Display* display, const char* emotion, bool interrupt_wake = true) {
    if (display == nullptr) {
        return;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (interrupt_wake) {
        Board::GetInstance().ReleaseWakeForEmotion();
    } else if (GrokiWakeOwnsDisplay()) {
        return;
    }
    RememberDisplayEmotion(emotion);
#else
    (void)interrupt_wake;
#endif
    display->SetEmotion(emotion);
}
