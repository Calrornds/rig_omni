#pragma once

#include "board.h"
#include "display.h"
#include "sdkconfig.h"
#if defined(CONFIG_BOARD_TYPE_PUPPY)
#include "groki_wake.h"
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
#else
    (void)interrupt_wake;
#endif
    display->SetEmotion(emotion);
}
