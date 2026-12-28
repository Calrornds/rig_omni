#include "call_message.h"

#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

class Protocol {
public:
    explicit Protocol(int* alive) : alive_(alive) { *alive_ += 1; }
    ~Protocol() { *alive_ -= 1; }

private:
    int* alive_;
};

#include "session_policy.h"

template <class T>
struct CanPublish {
    template <class U, class = decltype(PublishIdleChannel(static_cast<Application*>(nullptr),
                                                           std::declval<const std::shared_ptr<U>&>()))>
    static std::true_type test(int);
    template <class>
    static std::false_type test(...);
    static constexpr bool value = decltype(test<T>(0))::value;
};

struct OtherChannel {};

struct IdleOpenHostOps {
    static inline int opens = 0;
    static inline Protocol* seen = nullptr;
    static inline Application* schedule_app = nullptr;
    static inline Application* finish_app = nullptr;
    static inline bool opened = false;
    static inline int ends = 0;
    static inline bool held_owner = false;
    static inline Protocol* held_channel = nullptr;
    static inline std::function<void()> queued;

    static bool Open(Protocol* channel) {
        opens++;
        seen = channel;
        return true;
    }

    template <class Callback>
    static void Schedule(Application* self, Callback callback) {
        schedule_app = self;
        queued = std::move(callback);
    }

    static void Finish(Application* self, bool was_opened, PublishedIdleChannel published) {
        finish_app = self;
        opened = was_opened;
        held_owner = static_cast<bool>(published.owner);
        held_channel = published.channel;
    }

    static void End() { ends++; }
};

namespace {

int failures = 0;

void Expect(BridgeControl actual, BridgeControl expected, const char* name) {
    if (actual == expected) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

std::string ReadFile(const char* path) {
    std::ifstream in(path);
    if (!in) {
        return {};
    }
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string ReadRepoFile(const char* relative) {
    std::string direct = ReadFile(relative);
    if (!direct.empty()) {
        return direct;
    }
    std::string nested = std::string("../") + relative;
    return ReadFile(nested.c_str());
}

std::string SliceBetween(const std::string& text, const char* start, const char* end) {
    auto from = text.find(start);
    if (from == std::string::npos) {
        return {};
    }
    auto to = text.find(end, from);
    if (to == std::string::npos) {
        return text.substr(from);
    }
    return text.substr(from, to - from);
}

int CountNeedle(const std::string& text, const char* needle) {
    int count = 0;
    for (size_t pos = 0; (pos = text.find(needle, pos)) != std::string::npos; pos += 1) {
        count++;
    }
    return count;
}

}  // namespace

int main() {
    Expect(ClassifyBridgeControl("call", "start"), BridgeControl::kCallStart, "call state start");
    Expect(ClassifyBridgeControl("call", "stop"), BridgeControl::kCallStop, "call state stop");
    Expect(ClassifyBridgeControl("call", "pause"), BridgeControl::kIgnore, "call state invalid");
    Expect(ClassifyBridgeControl("call", nullptr), BridgeControl::kIgnore, "call without state");
    Expect(ClassifyBridgeControl("keepalive", nullptr), BridgeControl::kKeepalive, "keepalive");

    auto closed = []() { return false; };
    auto opened = []() { return true; };
    IdleOpenInput due;
    due.enabled = true;
    due.state = kDeviceStateIdle;
    Expect(PlanIdleOpen(due, closed) == IdleOpenPlace::kOffMainLoop, "idle retry opens off the main loop");
    IdleOpenInput inflight = due;
    inflight.open_in_flight = true;
    Expect(PlanIdleOpen(inflight, closed) == IdleOpenPlace::kSkip, "an open already running is not started again");
    Expect(PlanIdleOpen(due, opened) == IdleOpenPlace::kTrackOpen, "an open channel is tracked");
    IdleOpenInput was_open = due;
    was_open.session_was_open = true;
    Expect(PlanIdleOpen(was_open, closed) == IdleOpenPlace::kRearm, "a dropped session rearms the retry");
    IdleOpenInput waiting = due;
    waiting.retry_wait = 5;
    Expect(PlanIdleOpen(waiting, closed) == IdleOpenPlace::kWait, "a retry wait above one tick waits");
    IdleOpenInput last_wait = due;
    last_wait.retry_wait = 1;
    Expect(PlanIdleOpen(last_wait, closed) == IdleOpenPlace::kOffMainLoop, "the last retry tick opens off the main loop");
    IdleOpenInput listening = due;
    listening.state = kDeviceStateListening;
    Expect(PlanIdleOpen(listening, closed) == IdleOpenPlace::kRearm, "listening without a channel rearms");
    IdleOpenInput connecting = due;
    connecting.state = kDeviceStateConnecting;
    Expect(PlanIdleOpen(connecting, closed) == IdleOpenPlace::kSkip, "connecting does not start an idle open");
    Expect(IdleOpenHoldsChannel(true), "chat leaves while idle open holds the channel");
    Expect(!IdleOpenHoldsChannel(false), "chat proceeds when no idle open is running");

    int reads = 0;
    auto counted = [&]() {
        reads++;
        return false;
    };
    IdleOpenInput disabled = due;
    disabled.enabled = false;
    Expect(PlanIdleOpen(disabled, counted) == IdleOpenPlace::kSkip && reads == 0,
           "a disabled idle open does not read the channel");
    reads = 0;
    Expect(PlanIdleOpen(inflight, counted) == IdleOpenPlace::kSkip && reads == 0,
           "an open already running does not read the channel");
    reads = 0;
    Expect(PlanIdleOpen(connecting, counted) == IdleOpenPlace::kSkip && reads == 0,
           "connecting does not read the channel");
    reads = 0;
    Expect(PlanIdleOpen(due, counted) == IdleOpenPlace::kOffMainLoop && reads == 1,
           "idle with guards passed reads the channel once");
    reads = 0;
    Expect(PlanIdleOpen(listening, counted) == IdleOpenPlace::kRearm && reads == 1,
           "listening with guards passed reads the channel once");
    reads = 0;
    IdleOpenInput speaking = due;
    speaking.state = kDeviceStateSpeaking;
    Expect(PlanIdleOpen(speaking, counted) == IdleOpenPlace::kRearm && reads == 1,
           "speaking with guards passed reads the channel once");

    const std::string application = ReadRepoFile("main/application.cc");
    const std::string policy = ReadRepoFile("main/protocols/session_policy.h");
    Expect(!application.empty() && !policy.empty(), "idle session sources are readable");
    Expect(application.find("TouchWhileOpeningIdle") == std::string::npos,
           "application.cc does not compare TouchWhileOpeningIdle");
    Expect(application.find("ChannelTouch") == std::string::npos, "application.cc does not name ChannelTouch");
    Expect(application.find("if (opening_idle_session_.load())") == std::string::npos,
           "application.cc does not branch on a raw idle-open flag");
    Expect(application.find("|| opening_idle_session_.load()") == std::string::npos,
           "application.cc does not fold a raw idle-open flag into another condition");
    Expect(CountNeedle(application, "IdleOpenHoldsChannel(") >= 16,
           "application.cc asks the single idle-open predicate at every former site");
    const std::string maintain = SliceBetween(application, "void Application::MaintainIdleSession()",
                                              "void Application::BeginCallListening()");
    Expect(!maintain.empty(), "MaintainIdleSession is present");
    Expect(maintain.find("open_input.enabled && !open_input.open_in_flight") == std::string::npos,
           "MaintainIdleSession does not repeat the enabled and in-flight guards");
    Expect(maintain.find("kDeviceStateListening") == std::string::npos &&
               maintain.find("kDeviceStateSpeaking") == std::string::npos,
           "MaintainIdleSession does not repeat the idle-open state guard");
    Expect(policy.find("IdleOpenHoldsChannel") != std::string::npos, "session policy owns the idle-open predicate");
    Expect(policy.find("TouchWhileOpeningIdle") == std::string::npos, "session policy drops the two-value wrapper");
    Expect(policy.find("ChannelTouch") == std::string::npos, "session policy drops ChannelTouch");
    Expect(!CallStopLeaves(false), "call stop leaves a local conversation alone");
    Expect(CallStopLeaves(true), "call stop leaves a remote call");
    Expect(WakeContinuesOnOpenIdle(kDeviceStateIdle, true), "wake word continues when idle already has a channel");
    Expect(!WakeContinuesOnOpenIdle(kDeviceStateListening, true), "listening does not use the idle channel path");

    auto app = reinterpret_cast<Application*>(static_cast<uintptr_t>(1));
    int alive = 0;
    {
        auto owned = std::make_shared<Protocol>(&alive);
        Protocol* raw = owned.get();
        auto published = PublishIdleChannel(app, owned);
        auto scheduled = published;
        Expect(published.app == app && published.channel == raw,
               "idle open publishes the channel captured on the main loop");
        owned.reset();
        Expect(alive > 0 && published.channel == raw,
               "the idle open keeps the protocol after its owner drops it");
        published = {};
        Expect(alive > 0 && scheduled.channel == raw,
               "clearing the published channel leaves the scheduled copy alive");
        std::function<void()> queued;
        int alive_at_schedule = -1;
        DeliverIdleOpenOnMain(
            std::move(scheduled),
            [&](auto callback) {
                alive_at_schedule = alive;
                queued = std::move(callback);
            },
            [&](PublishedIdleChannel held) {
                Expect(held.channel == raw && alive > 0, "the schedule callback receives the live protocol");
            });
        Expect(!scheduled.owner && alive_at_schedule > 0 && alive > 0,
               "the task leaves the protocol inside the callback schedule stores");
        queued();
        Expect(alive == 0, "the schedule callback releases the protocol when it finishes");
    }
    {
        auto owned = std::make_shared<Protocol>(&alive);
        Protocol* raw = owned.get();
        auto published = PublishIdleChannel(app, owned);
        owned.reset();
        std::function<void()> queued;
        int open_calls = 0;
        bool opened_seen = false;
        OpenIdleChannelOffMain(
            published,
            [&](Protocol* channel) {
                open_calls++;
                Expect(channel == raw, "idle open calls open on the published protocol");
                return true;
            },
            [&](auto callback) { queued = std::move(callback); },
            [&](bool opened, PublishedIdleChannel held) {
                opened_seen = opened;
                Expect(held.app == app && held.owner && held.owner.get() == raw && alive > 0,
                       "idle open hands the published owner to the main callback");
            });
        Expect(open_calls == 1 && published.owner && published.owner.get() == raw,
               "idle open keeps the caller's copy and opens the published protocol once");
        published = {};
        Expect(alive > 0, "the queued callback keeps the protocol after the caller drops it");
        queued();
        Expect(opened_seen, "idle open reports the open result on main");
        Expect(alive == 0, "the idle-open callback releases the protocol when it finishes");
    }
    {
        int open_calls = 0;
        std::function<void()> queued;
        OpenIdleChannelOffMain(
            PublishIdleChannel(app, std::shared_ptr<Protocol>{}),
            [&](Protocol*) {
                open_calls++;
                return true;
            },
            [&](auto callback) { queued = std::move(callback); },
            [&](bool opened, PublishedIdleChannel held) {
                Expect(!opened && held.channel == nullptr && !held.owner,
                       "idle open with no protocol delivers an empty channel");
            });
        Expect(open_calls == 0, "idle open does not call open without a protocol");
        queued();
    }
    {
        auto owned = std::make_shared<Protocol>(&alive);
        Protocol* raw = owned.get();
        PublishedIdleChannel slot = PublishIdleChannel(app, owned);
        owned.reset();
        std::function<void()> queued;
        int open_calls = 0;
        Application* seen_app = nullptr;
        OpenIdleSlotOffMain(
            &slot,
            [&](Protocol* channel) {
                open_calls++;
                Expect(channel == raw, "idle slot opens the protocol stored in the slot");
                return true;
            },
            [&](Application* self, auto callback) {
                seen_app = self;
                queued = std::move(callback);
            },
            [&](Application* self, bool opened, PublishedIdleChannel held) {
                Expect(self == app && opened && held.app == app && held.owner && held.owner.get() == raw &&
                           held.channel == raw && alive > 0,
                       "idle slot delivers the slot app and owner on main");
            });
        Expect(open_calls == 1 && seen_app == app && slot.channel == raw && slot.owner && slot.owner.get() == raw &&
                   alive > 0,
               "idle slot reads the channel and app before the slot is dropped");
        slot = {};
        Expect(alive > 0, "idle slot keeps the protocol after the slot is cleared");
        queued();
        Expect(alive == 0, "idle slot callback releases the protocol when it finishes");
    }
    {
        auto owned = std::make_shared<Protocol>(&alive);
        Protocol* raw = owned.get();
        PublishedIdleChannel slot = PublishIdleChannel(app, owned);
        owned.reset();
        IdleOpenHostOps::opens = 0;
        IdleOpenHostOps::ends = 0;
        IdleOpenHostOps::seen = nullptr;
        IdleOpenHostOps::queued = nullptr;
        IdleOpenTask<IdleOpenHostOps>(static_cast<void*>(&slot));
        Expect(IdleOpenHostOps::opens == 1 && IdleOpenHostOps::seen == raw && IdleOpenHostOps::schedule_app == app &&
                   IdleOpenHostOps::ends == 1 && slot.channel == raw && slot.owner && slot.owner.get() == raw &&
                   alive > 0,
               "idle task opens the protocol stored in the slot");
        slot = {};
        Expect(alive > 0, "idle task keeps the protocol after the slot is cleared");
        IdleOpenHostOps::queued();
        Expect(IdleOpenHostOps::finish_app == app && IdleOpenHostOps::opened && IdleOpenHostOps::held_owner &&
                   IdleOpenHostOps::held_channel == raw,
               "idle task delivers the slot owner on main");
        Expect(alive == 0, "idle task callback releases the protocol when it finishes");
    }
    std::shared_ptr<Protocol> none;
    auto absent = PublishIdleChannel(app, none);
    Expect(absent.channel == nullptr, "idle open without a protocol publishes an empty channel");
    Expect(CanPublish<Protocol>::value && !CanPublish<OtherChannel>::value,
           "publish accepts a protocol and rejects another type");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
