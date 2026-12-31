#include "../main/boards/puppy/zero_pos_store.h"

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
    Expect(ZeroPosInRange(200), "200 is a valid zero");
    Expect(ZeroPosInRange(2800), "2800 is a valid zero");
    Expect(!ZeroPosInRange(199), "199 is rejected");
    Expect(!ZeroPosInRange(2801), "2801 is rejected");

    uint32_t good[5] = {2400, 600, 2400, 600, 1500};
    uint32_t bad[5] = {2400, 600, 199, 600, 1500};
    Expect(ZeroPosBlockValid(good, 5), "a calibrated block in range is accepted");
    Expect(!ZeroPosBlockValid(bad, 5), "a block with one out-of-range zero is rejected");
    Expect(!ZeroPosBlockValid(nullptr, 5), "a missing block is rejected");

    Expect(ChooseZeroPosSource(true, true) == ZeroPosSource::Nvs,
           "NVS wins when both copies are valid");
    Expect(ChooseZeroPosSource(false, true) == ZeroPosSource::Flash,
           "after an NVS erase the flash copy is used");
    Expect(ChooseZeroPosSource(false, false) == ZeroPosSource::None,
           "no valid copy means the robot is uncalibrated");
    Expect(ChooseZeroPosSource(true, false) == ZeroPosSource::Nvs,
           "NVS alone is enough after an assets flash");

    uint32_t old_flash[5] = {2400, 600, 2400, 600, 1500};
    uint32_t recalibrated[5] = {2100, 700, 2200, 800, 1600};
    Expect(ZeroPosBlockValid(old_flash, 5) && ZeroPosBlockValid(recalibrated, 5),
           "both the old flash value and the new calibration are in range");
    Expect(ChooseZeroPosSource(false, ZeroPosBlockValid(recalibrated, 5)) == ZeroPosSource::Flash,
           "after recalibration and an NVS erase the new flash copy is the one restored");
    Expect(!ZeroPosBlocksEqual(old_flash, recalibrated, 5),
           "a stale flash copy does not match the NVS calibration");
    Expect(ZeroPosFlashNeedsRewrite(true, true, ZeroPosBlocksEqual(old_flash, recalibrated, 5)),
           "a valid NVS calibration rewrites a stale flash copy");
    Expect(!ZeroPosFlashNeedsRewrite(true, false, false),
           "an invalid flash copy is left alone so an assets image is not overwritten");
    Expect(!ZeroPosFlashNeedsRewrite(true, true, true),
           "matching copies do not rewrite flash");
    Expect(ChooseZeroPosSource(true, true) == ZeroPosSource::Nvs &&
               !ZeroPosBlocksEqual(old_flash, recalibrated, 5),
           "NVS still wins over a stale flash copy");
    Expect(ZeroPosShouldDropStaleNvs(false),
           "a failed NVS save drops the old NVS calibration");
    Expect(!ZeroPosShouldDropStaleNvs(true),
           "a successful NVS save keeps the new NVS calibration");
    Expect(ChooseZeroPosSource(false, true) == ZeroPosSource::Flash,
           "after a failed NVS save the new flash copy is the one restored");

    Expect(ChooseFactoryZeroPosSource(true, true, true, true, true) == FactoryZeroPosSource::Factory,
           "a valid factory calibration wins over flash and nvs");
    Expect(ChooseFactoryZeroPosSource(true, true, false, true, true) == FactoryZeroPosSource::Flash,
           "with factory ready, flash wins when the factory blob is missing");
    Expect(ChooseFactoryZeroPosSource(true, false, false, true, true) == FactoryZeroPosSource::Nvs,
           "before migration, nvs wins over flash when the factory blob is missing");
    Expect(ChooseFactoryZeroPosSource(true, false, false, false, true) == FactoryZeroPosSource::Nvs,
           "before migration, nvs is used only when factory and flash are missing");
    Expect(ChooseFactoryZeroPosSource(true, true, false, false, true) == FactoryZeroPosSource::None,
           "after migration, leftover nvs does not restore calibration");
    Expect(ChooseFactoryZeroPosSource(false, false, false, true, true) == FactoryZeroPosSource::Nvs,
           "without nvs_fab, nvs wins over flash");
    Expect(ChooseFactoryZeroPosSource(false, false, false, true, false) == FactoryZeroPosSource::Flash,
           "without nvs_fab, flash is used when nvs is missing");
    Expect(ChooseFactoryZeroPosSource(false, false, false, false, false) == FactoryZeroPosSource::None,
           "without nvs_fab, no valid copy means uncalibrated");
    Expect(!FactoryCalibrationMayReadCurrentNvs(true, true),
           "after migration leftover current nvs is not a calibration fallback");
    Expect(FactoryCalibrationMayReadCurrentNvs(true, false),
           "before migration current nvs remains a calibration fallback");
    Expect(FactoryCalibrationMayReadCurrentNvs(false, false),
           "without nvs_fab current nvs remains a calibration fallback");
    Expect(ChooseFactoryZeroPosSource(true, true, false, true, true) == FactoryZeroPosSource::Flash,
           "after migration the chooser still prefers flash over leftover nvs");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "zero_pos_store_test passed\n";
    return 0;
}
