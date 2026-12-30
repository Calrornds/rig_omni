#include "../main/boards/puppy/boot_click_suppress.h"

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
    BootClickSuppress state;

    ArmBootClickSuppress(&state, 1000);
    Expect(ConsumeBootClickSuppress(&state, 1100),
           "the leftover calibration click is ignored");
    Expect(!ConsumeBootClickSuppress(&state, 1200),
           "the click after that leftover is kept");

    ArmBootClickSuppress(&state, 2000);
    ClearBootClickSuppressOnPress(&state, false, 2100);
    Expect(!ConsumeBootClickSuppress(&state, 2200),
           "a press outside calibration clears a leftover suppress");

    ArmBootClickSuppress(&state, 3000);
    ClearBootClickSuppressOnPress(&state, true, 3100);
    Expect(ConsumeBootClickSuppress(&state, 3200),
           "a press during calibration leaves the leftover suppress armed");

    ArmBootClickSuppress(&state, 4000);
    Expect(!ConsumeBootClickSuppress(&state, 4000 + kBootClickSuppressTimeoutMs),
           "a leftover suppress expires so a later click is kept");

    ArmBootClickSuppress(&state, 5000);
    ClearBootClickSuppressOnPress(&state, true, 5000 + kBootClickSuppressTimeoutMs);
    Expect(!state.armed, "an expired suppress is cleared even during calibration");

    ArmBootClickSuppress(&state, 6000);
    ClearBootClickSuppressOnPress(&state, false, 6100);
    Expect(!ConsumeBootClickSuppress(&state, 6200),
           "the emergency-stop click after a missed leftover is kept");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "boot_click_suppress_test passed\n";
    return 0;
}
