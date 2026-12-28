#include "rig_blocks_link.h"
#include "rig_repl.h"

float vx = 0;
float vyaw = 0;

#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>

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

std::string ReadOpened(std::ifstream& in) {
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string ReadRepoFile(const char* path, const char* argv0) {
    std::ifstream direct(path);
    if (direct) {
        return ReadOpened(direct);
    }
    if (argv0 == nullptr) {
        return {};
    }
    std::string exe(argv0);
    const auto slash = exe.find_last_of("\\/");
    if (slash == std::string::npos) {
        return {};
    }
    std::string dir = exe.substr(0, slash);
    std::ifstream from_exe(dir + "/../../" + path);
    if (!from_exe) {
        from_exe.open(dir + "\\..\\..\\" + path);
    }
    if (!from_exe) {
        return {};
    }
    return ReadOpened(from_exe);
}

struct Capture {
    int calls = 0;
    int unlocked = 0;
    int fail_at = -1;
    bool drop_conn = false;
    std::string bytes;
};

int CaptureNotify(uint16_t conn, uint16_t tx, const uint8_t* data, size_t len, void* user) {
    (void)conn;
    (void)tx;
    auto* cap = static_cast<Capture*>(user);
    cap->calls++;
    if (RigBlocksLinkMutexAvailable()) {
        cap->unlocked++;
    }
    if (data != nullptr && len > 0) {
        cap->bytes.append(reinterpret_cast<const char*>(data), len);
    }
    if (cap->drop_conn) {
        RigBlocksLinkSetConn(kRigBlocksConnNone);
    }
    if (cap->fail_at >= 0 && cap->calls == cap->fail_at) {
        return -1;
    }
    return 0;
}

void ArmLink() {
    RigReplReset();
    RigReplSetFlush(nullptr, nullptr);
    RigReplSetNotifyMax(4);
    RigBlocksLinkOnStart();
    RigBlocksLinkSetConn(7);
    *RigBlocksTxHandleSlot() = 3;
}

void TestSourceHasNoPrivateHostLock(const char* argv0) {
    const std::string ble = ReadRepoFile("main/boards/puppy/rig_blocks_ble.cc", argv0);
    const std::string link = ReadRepoFile("main/boards/puppy/rig_blocks_link.cc", argv0);
    Expect(!ble.empty() && !link.empty(), "sync sources are readable");
    Expect(ble.find("ble_hs_lock") == std::string::npos &&
               ble.find("ble_hs_unlock") == std::string::npos,
           "ble file does not call the private host lock");
    Expect(link.find("ble_hs_lock") == std::string::npos &&
               link.find("ble_hs_unlock") == std::string::npos,
           "link file does not call the private host lock");
    Expect(ble.find("ble_gatts_notify_custom") != std::string::npos,
           "notify still goes through the public GATT API");
    Expect(ble.find("RigBlocksFlush") != std::string::npos, "flush uses the link helper");
}

void TestDownLinkDiscards() {
    ArmLink();
    RigReplOnSubscribe();
    RigBlocksLinkSetAccepting(false);
    Capture cap;
    RigBlocksFlush(CaptureNotify, &cap);
    Expect(cap.calls == 0, "a down link does not notify");
    uint8_t buf[8];
    Expect(RigReplDrain(buf, sizeof(buf)) == 0, "a down link discards pending bytes");
}

void TestNotifyOutsideMutex() {
    ArmLink();
    RigReplOnSubscribe();
    RigReplOnSubscribe();
    RigReplOnSubscribe();
    Capture cap;
    RigBlocksFlush(CaptureNotify, &cap);
    Expect(cap.calls == 3, "mtu chunks the queued prompts");
    Expect(cap.unlocked == cap.calls, "notify runs without the link mutex");
    Expect(cap.bytes == ">>> >>> >>> ", "chunks keep prompt order");
}

void TestNotifyFailureStops() {
    ArmLink();
    RigReplOnSubscribe();
    RigReplOnSubscribe();
    RigReplOnSubscribe();
    Capture cap;
    cap.fail_at = 2;
    RigBlocksFlush(CaptureNotify, &cap);
    Expect(cap.calls == 2, "a failed notify does not send the rest");
    uint8_t buf[8];
    Expect(RigReplDrain(buf, sizeof(buf)) == 0, "a failed notify discards the rest");
}

void TestReenterFromNotify() {
    ArmLink();
    RigReplOnSubscribe();
    RigReplOnSubscribe();
    Capture cap;
    cap.drop_conn = true;
    RigBlocksFlush(CaptureNotify, &cap);
    Expect(cap.calls == 1, "dropping the connection from notify does not deadlock");
    Expect(cap.unlocked == 1, "re-entered notify still sees the mutex free");
    uint8_t buf[8];
    Expect(RigReplDrain(buf, sizeof(buf)) == 0, "bytes after the drop are discarded");
}

void TestConcurrentFlushAndConn() {
    ArmLink();
    std::atomic<bool> run{true};
    std::thread toggler([&run]() {
        while (run.load()) {
            RigBlocksLinkSetConn(7);
            RigBlocksLinkClearConn();
            RigBlocksLinkSetAccepting(true);
        }
    });
    for (int i = 0; i < 200; ++i) {
        RigReplOnSubscribe();
        Capture cap;
        RigBlocksFlush(CaptureNotify, &cap);
    }
    run.store(false);
    toggler.join();
    Expect(true, "concurrent flush and connection updates finish");
}

}  // namespace

int main(int argc, char** argv) {
    const char* argv0 = argc > 0 ? argv[0] : nullptr;
    TestSourceHasNoPrivateHostLock(argv0);
    TestDownLinkDiscards();
    TestNotifyOutsideMutex();
    TestNotifyFailureStops();
    TestReenterFromNotify();
    TestConcurrentFlushAndConn();
    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
