#pragma once

class Display {
public:
    virtual ~Display() = default;
    virtual void ShowNotification(const char* notification, int duration_ms = 3000);
};

const char* HostLastNotification();
void HostClearNotification();
