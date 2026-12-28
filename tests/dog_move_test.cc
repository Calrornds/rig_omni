#include "dog_move.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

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

bool Moving(const DogMoveSample& sample, float vx, float vyaw) {
    return sample.vx == vx && sample.vyaw == vyaw && !sample.write_stop;
}

bool Stopped(const DogMoveSample& sample, bool write_stop) {
    return sample.vx == 0.0f && sample.vyaw == 0.0f && sample.write_stop == write_stop;
}

void TestTimedMoveStopsAtDeadline() {
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300);
    Expect(Moving(DogMoveTick(0), 22.0f, -28.0f), "time 300 is moving at t=0");
    Expect(Moving(DogMoveTick(299), 22.0f, -28.0f), "time 300 is still moving at t=299");
    Expect(Stopped(DogMoveTick(300), true), "time 300 stops at t=300");
    Expect(Stopped(DogMoveTick(500), false), "a later tick does not stop again");
}

void TestZeroTimeHolds() {
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -14.0f, 0);
    Expect(Moving(DogMoveTick(10000), 22.0f, -14.0f), "time 0 with speed is still moving at t=10000");
}

void TestZeroSpeedStopsNow() {
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -14.0f, 0);
    DogMoveCommand(10, 0.0f, 0.0f, 0);
    Expect(Stopped(DogMoveTick(10), false), "time 0 and 0/0 stops immediately");
    Expect(Stopped(DogMoveTick(10000), false), "a 0/0 stop is still stopped at t=10000");

    DogMoveCommand(0, 22.0f, 0.0f, 8000);
    DogMoveCommand(20, 0.0f, 0.0f, 4000);
    Expect(Stopped(DogMoveTick(20), false), "0/0 with a nonzero time stops immediately");
    Expect(Stopped(DogMoveTick(4020), false), "the stop time does not fire later");
}

std::string ReadRepoFile(const char* path) {
    std::ifstream in(path);
    if (!in) {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string SliceBetween(const std::string& text, const char* begin, const char* end) {
    const auto start = text.find(begin);
    if (start == std::string::npos) {
        return {};
    }
    if (end == nullptr || end[0] == '\0') {
        return text.substr(start);
    }
    const auto stop = text.find(end, start + 1);
    if (stop == std::string::npos) {
        return text.substr(start);
    }
    return text.substr(start, stop - start);
}

void ApplyTick(int64_t now_ms, float* published_vx, float* published_vyaw) {
    DogMoveTick(now_ms, published_vx, published_vyaw);
}

void TestWriterKeepsSpeedAfterDeadline() {
    float published_vx = 0.0f;
    float published_vyaw = 0.0f;
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    DogMoveWrite(&published_vx, &published_vyaw, 50.0f, 12.0f);
    ApplyTick(300, &published_vx, &published_vyaw);
    Expect(published_vx == 50.0f && published_vyaw == 12.0f,
           "a writer that cancelled keeps its speed after the old deadline");
    ApplyTick(500, &published_vx, &published_vyaw);
    Expect(published_vx == 50.0f && published_vyaw == 12.0f,
           "a later tick still leaves the writer speed");
}

void TestDeadlineStillStopsWhenNobodyWrote() {
    float published_vx = 0.0f;
    float published_vyaw = 0.0f;
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    ApplyTick(299, &published_vx, &published_vyaw);
    Expect(published_vx == 22.0f && published_vyaw == -28.0f, "deadline stop waits until 300");
    ApplyTick(300, &published_vx, &published_vyaw);
    Expect(published_vx == 0.0f && published_vyaw == 0.0f, "deadline still stops when nobody wrote");
}

void TestTickYieldStopZerosOtherAxis() {
    float published_vx = 0.0f;
    float published_vyaw = 0.0f;
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    DogMoveSample expired = DogMoveTick(300);
    Expect(expired.write_stop, "tick at 300 asks for a stop");
    DogMoveYield(&published_vx, &published_vyaw, true, 220.0f, false, 0.0f);
    DogMoveWriteStopIfCurrent(expired.epoch, &published_vx, &published_vyaw);
    Expect(published_vx == 220.0f, "vx yield after tick keeps the new vx");
    Expect(published_vyaw == 0.0f, "vx yield after tick zeros the plan yaw");

    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    expired = DogMoveTick(300);
    DogMoveYield(&published_vx, &published_vyaw, false, 0.0f, true, 280.0f);
    DogMoveWriteStopIfCurrent(expired.epoch, &published_vx, &published_vyaw);
    Expect(published_vyaw == 280.0f, "vyaw yield after tick keeps the new yaw");
    Expect(published_vx == 0.0f, "vyaw yield after tick zeros the plan vx");
}

void TestCommandPublishThenCancelLeavesNoSpeed() {
    float published_vx = 0.0f;
    float published_vyaw = 0.0f;
    DogMoveCancel();
    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    Expect(published_vx == 22.0f && published_vyaw == -28.0f, "command publishes speed before it returns");
    DogMoveYield(&published_vx, &published_vyaw, true, 220.0f, false, 0.0f);
    Expect(published_vx == 220.0f && published_vyaw == 0.0f, "yield writes its axis and zeros the other");
    DogMoveSample later = DogMoveTick(300);
    Expect(!later.write_stop, "a yielded plan does not stop later");
    Expect(published_vx == 220.0f && published_vyaw == 0.0f, "a later tick leaves the yield speed");

    DogMoveCommand(0, 22.0f, -28.0f, 300, &published_vx, &published_vyaw);
    DogMoveCancel(&published_vx, &published_vyaw);
    later = DogMoveTick(300);
    Expect(published_vx == 0.0f && published_vyaw == 0.0f, "cancel zeros published speed under the same lock");
    Expect(!later.write_stop, "a cancelled plan does not stop later");
}

void TestWriterSourcesCancelBeforeWrite() {
    const std::string remote = ReadRepoFile("main/boards/puppy/ble_remote_rx.cc");
    const std::string blocks = ReadRepoFile("main/boards/puppy/rig_blocks_ble.cc");
    const std::string robot = ReadRepoFile("main/boards/puppy/robot.cc");
    const std::string action = ReadRepoFile("main/boards/puppy/robot_action.cc");
    const std::string safety = ReadRepoFile("main/boards/puppy/rig_safety.cc");
    const std::string safety_h = ReadRepoFile("main/boards/puppy/rig_safety.h");
    const std::string safety_test = ReadRepoFile("tests/rig_safety_test.cc");
    const std::string module = ReadRepoFile("main/boards/puppy/rig_module.cc");
    const std::string gamepad = ReadRepoFile("main/boards/puppy/ble_gamepad.cc");
    const std::string board = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string repl = ReadRepoFile("main/boards/puppy/rig_repl.cc");
    Expect(!remote.empty() && !blocks.empty() && !robot.empty() && !action.empty() && !safety.empty() &&
               !safety_h.empty() && !safety_test.empty() && !module.empty() && !gamepad.empty() &&
               !board.empty() && !repl.empty(),
           "move writer sources are readable");

    const std::string remote_rx = SliceBetween(remote, "void ble_remote_on_rx(", "");
    Expect(remote_rx.find("DogMoveYield(&vx, &vyaw, false, 0.0f, true, 0.0f)") != std::string::npos,
           "remote yaw timeout writes vyaw under the DogMove lock");
    Expect(SliceBetween(remote_rx, "case 0x30:", "case 0x32:").find("DogMoveYield(") != std::string::npos,
           "remote vx write yields under the DogMove lock");
    Expect(SliceBetween(remote_rx, "case 0x32:", "case 0x35:").find("DogMoveYield(") != std::string::npos,
           "remote vyaw write yields under the DogMove lock");
    Expect(SliceBetween(remote_rx, "case 0x3E:", "case 0x03:").find("DogMoveCancel(&vx, &vyaw)") != std::string::npos,
           "remote action stop writes zeros under the DogMove lock");

    const std::string apply = SliceBetween(blocks, "static void rig_blocks_apply()", "static int rig_blocks_notify");
    Expect(SliceBetween(apply, "case kRigEffectForward:", "case kRigEffectStop:").find("DogMoveWrite(") !=
               std::string::npos,
           "Rig Blocks forward writes under the DogMove lock");
    Expect(SliceBetween(apply, "case kRigEffectStop:", "case kRigEffectWave:").find("DogMoveCancel(&vx, &vyaw)") !=
               std::string::npos,
           "Rig Blocks stop writes zeros under the DogMove lock");
    Expect(SliceBetween(apply, "case kRigEffectWave:", "default:").find("DogMoveCancel(&vx, &vyaw)") != std::string::npos,
           "Rig Blocks wave writes zeros under the DogMove lock");

    const std::string manufacturer = SliceBetween(robot, "void lulu_ble_on_rx_bytes(", "");
    Expect(SliceBetween(manufacturer, "case 0x30:", "case 0x32:").find("DogMoveYield(") != std::string::npos,
           "manufacturer vx write yields under the DogMove lock");
    Expect(SliceBetween(manufacturer, "case 0x32:", "case 0x3E:").find("DogMoveYield(") != std::string::npos,
           "manufacturer vyaw write yields under the DogMove lock");
    Expect(SliceBetween(manufacturer, "case 0x3E:", "default:").find("DogMoveCancel(&vx, &vyaw)") != std::string::npos,
           "manufacturer action stop writes zeros under the DogMove lock");

    Expect(SliceBetween(action, "void normal_state()", "void Updated_Counter()").find("DogMoveCancel(&vx, &vyaw)") !=
               std::string::npos,
           "normal_state writes zeros under the DogMove lock");

    const std::string dog_tool =
        SliceBetween(module, "const char* rig_tool_dog_move(", "const char* rig_tool_action(");
    Expect(dog_tool.find("DogMoveCommand(") != std::string::npos, "dog move tool still arms DogMove");
    Expect(dog_tool.find("DogMoveCancel(") == std::string::npos &&
               dog_tool.find("DogMoveYield(") == std::string::npos,
           "dog move tool applies DogMove sample without cancelling it");
    Expect(dog_tool.find("*vx =") == std::string::npos && dog_tool.find("*vyaw =") == std::string::npos,
           "dog move tool publishes under the DogMove lock");

    const std::string command_move =
        SliceBetween(safety, "void RigSafetyCommandMove(", "RigBootClick RigSafetyBootClick(");
    Expect(command_move.find("DogMoveCommand(") != std::string::npos, "script move still arms DogMove");
    Expect(command_move.find("DogMoveCancel(") == std::string::npos &&
               command_move.find("DogMoveYield(") == std::string::npos,
           "script move applies DogMove sample without cancelling it");
    Expect(command_move.find("*out_vx =") == std::string::npos && command_move.find("*out_vyaw =") == std::string::npos,
           "script move publishes under the DogMove lock");

    Expect(safety.find("RigSafetyPollStop") == std::string::npos, "RigSafetyPollStop is gone from rig_safety.cc");
    Expect(safety_h.find("RigSafetyPollStop") == std::string::npos, "RigSafetyPollStop is gone from rig_safety.h");
    Expect(safety_test.find("RigSafetyPollStop") == std::string::npos,
           "safety test no longer calls RigSafetyPollStop");
    Expect(safety_test.find("DogMoveTick(") != std::string::npos, "safety test ticks DogMove like firmware");
    Expect(safety_test.find("&vx, &vyaw") != std::string::npos, "safety test publishes the stop like firmware");

    Expect(gamepad.find("DogMoveCancel(") != std::string::npos, "gamepad still cancels before writing");
    Expect(gamepad.find("DogMoveWrite(") != std::string::npos, "gamepad writes speed under the DogMove lock");
    const std::string boot = SliceBetween(board, "ops.set_velocity", "RigSafetyEmergencyStop");
    Expect(boot.find("DogMoveCancel(") != std::string::npos, "boot emergency stop still cancels the plan");
    Expect(board.find("DogMoveTick(") != std::string::npos, "firmware still stops with DogMoveTick");
    Expect(board.find("DogMoveTick(esp_timer_get_time() / 1000, &vx, &vyaw)") != std::string::npos,
           "firmware tick writes the stop under the same lock");
    Expect(SliceBetween(repl, "void HaltMotion()", "std::string Trim").find("DogMoveCancel(&vx, &vyaw)") !=
               std::string::npos,
           "HaltMotion writes zeros under the DogMove lock");
    Expect(SliceBetween(repl, "void RigReplReset()", "void RigReplSetNotifyMax").find("DogMoveCancel(&vx, &vyaw)") !=
               std::string::npos,
           "repl reset writes zeros under the DogMove lock");
    Expect(SliceBetween(repl, "void RigReplOnDisconnect()", "void RigReplFeed").find("DogMoveCancel(&vx, &vyaw)") !=
               std::string::npos,
           "repl disconnect writes zeros under the DogMove lock");
}

void TestReplaceCancelsPreviousDeadline() {
    DogMoveCancel();
    DogMoveCommand(0, 10.0f, 0.0f, 5000);
    DogMoveCommand(100, 20.0f, 4.0f, 1000);
    Expect(Moving(DogMoveTick(1099), 20.0f, 4.0f), "move B is still moving before its own deadline");
    Expect(Stopped(DogMoveTick(1100), true), "move B stops on its own deadline");

    DogMoveCommand(0, 10.0f, 1.0f, 8000);
    DogMoveCommand(50, 0.0f, 0.0f, 0);
    Expect(Stopped(DogMoveTick(50), false), "a stop replaces move A");
    Expect(Stopped(DogMoveTick(8000), false), "move A does not resume after a stop");

    DogMoveCommand(0, 10.0f, 1.0f, 8000);
    DogMoveCancel();
    Expect(Stopped(DogMoveTick(100), false), "reset clears the current speed");
    Expect(Stopped(DogMoveTick(8000), false), "move A does not resume after reset");

    DogMoveCommand(0, 10.0f, 0.0f, 8000);
    DogMoveCommand(100, 7.0f, 3.0f, 0);
    Expect(Moving(DogMoveTick(8000), 7.0f, 3.0f), "move A does not cut a later hold");

    float published_vx = 10.0f;
    float published_vyaw = 1.0f;
    DogMoveCommand(0, 10.0f, 1.0f, 100);
    DogMoveSample expired = DogMoveTick(100);
    Expect(Stopped(expired, true), "the first move expires");
    DogMoveCommand(100, 7.0f, 3.0f, 0);
    published_vx = 7.0f;
    published_vyaw = 3.0f;
    Expect(!DogMoveWriteStopIfCurrent(expired.epoch, &published_vx, &published_vyaw),
           "a stale stop does not publish after a replacement");
    Expect(published_vx == 7.0f && published_vyaw == 3.0f, "a stale stop leaves the replacement speed");

    published_vx = 9.0f;
    published_vyaw = 8.0f;
    DogMoveCommand(0, 9.0f, 8.0f, 50);
    DogMoveSample fresh = DogMoveTick(50);
    Expect(DogMoveWriteStopIfCurrent(fresh.epoch, &published_vx, &published_vyaw),
           "a fresh stop publishes zeros");
    Expect(published_vx == 0.0f && published_vyaw == 0.0f, "a fresh stop zeros the published speed");
}

}  // namespace

int main() {
    TestTimedMoveStopsAtDeadline();
    TestZeroTimeHolds();
    TestZeroSpeedStopsNow();
    TestReplaceCancelsPreviousDeadline();
    TestWriterKeepsSpeedAfterDeadline();
    TestDeadlineStillStopsWhenNobodyWrote();
    TestTickYieldStopZerosOtherAxis();
    TestCommandPublishThenCancelLeavesNoSpeed();
    TestWriterSourcesCancelBeforeWrite();

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "dog_move_test passed\n";
    return 0;
}
