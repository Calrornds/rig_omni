#include "ble_remote_idle.h"

#include <iostream>

namespace {

int failures = 0;

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

}  // namespace

int main() {
    BleRemoteIdleReset();
    Expect(!BleRemoteIdleEnabled(), "boot leaves remote off");
    Expect(!BleRemoteIdleExpired(0), "off remote does not expire");
    Expect(!BleRemoteIdleExpired(kBleRemoteIdleMs + 1), "idle clock does not start at boot");

    BleRemoteIdleEnable(1000);
    Expect(BleRemoteIdleEnabled(), "request turns remote on");
    Expect(!BleRemoteIdleExpired(1000 + kBleRemoteIdleMs - 1), "still on before idle period");
    Expect(BleRemoteIdleExpired(1000 + kBleRemoteIdleMs), "idle period turns remote off");

    BleRemoteIdleNoteUse(1000 + 5000);
    Expect(!BleRemoteIdleExpired(1000 + 5000 + kBleRemoteIdleMs - 1), "use restarts the idle period");
    Expect(BleRemoteIdleExpired(1000 + 5000 + kBleRemoteIdleMs), "idle after last use");

    BleRemoteIdleDisable();
    Expect(!BleRemoteIdleEnabled(), "explicit disable turns remote off");
    BleRemoteIdleNoteUse(200000);
    Expect(!BleRemoteIdleEnabled(), "use while off does not enable remote");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "ble_remote_idle_test passed\n";
    return 0;
}
