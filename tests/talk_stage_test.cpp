/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Runs on the computer:
//   c++ -std=c++20 -O1 -Wall -Wextra -fsanitize=address,undefined -Icomponents/mooncake-ui/include \
//       tests/talk_stage_test.cpp main/apps/app_talk/view/stage/*.cpp components/mooncake-ui/src/core/animator.cc \
//       -o /tmp/talk_stage_test && /tmp/talk_stage_test
#include "../main/apps/app_talk/view/stage/stage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <utility>
#include <vector>

using talk::Drift;
using talk::Frame;
using talk::Mode;
using talk::PanelBrightness;
using talk::State;

namespace {

constexpr uint32_t FrameMs = 16;
constexpr uint32_t Second  = 1000;
constexpr uint32_t Minute  = 60 * Second;
constexpr uint32_t Hour    = 60 * Minute;

// Largest changes allowed between two frames, 16 ms apart. The fastest motion of the picture is PressSpring. Its
// steepest slope is 12.1 of its way per second, or 0.194 per frame, and 0.203 in the steps in which the library
// calculates it. The picture then needs at least five frames to appear or to go, which looks like a fade. Scale and
// height cover 0.06 and 10 pixels of the same motion. The shake starts with its highest speed, 270 pixels per second,
// or 4.3 pixels per frame.
constexpr float OpacityStep = 0.21f;
constexpr float ScaleStep   = 0.06f * OpacityStep;
constexpr float HeightStep  = 10.0f * OpacityStep;
constexpr float SideStep    = 4.4f;

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                              \
        }                                                              \
    } while (0)

// Drives Stage as TalkUi and AppTalk do, and checks in every frame what must always be true.
class Screen {
public:
    State state{.mode = Mode::Muted, .connected = true, .brightness = 80};
    bool touched = false;  // A button or the screen.
    int commands = 0;      // Changes of brightness.

    void frame(uint32_t ms = FrameMs)
    {
        if (_started) state.now += ms;
        if (touched || state.mode != _last.mode) _active = state.now;
        state.idleMs = state.now - _active;

        const bool changed = !_started || state.mode != _last.mode || state.leaving != _last.leaving ||
                             state.connected != _last.connected || state.listening != _last.listening ||
                             state.blocked != _last.blocked;
        const Frame before = _stage.frame();
        const int light    = _stage.brightness();
        if (changed) _stage.animateTo(state);
        _stage.update(state, _started ? std::min(ms, talk::theme::MaxStepMs) : 0);

        const Frame now = _stage.frame();
        CHECK(now.opacity >= 0.0f && now.opacity <= 1.0f);
        CHECK(now.scale > 0.93f && now.scale <= 1.0f);
        CHECK(_stage.brightness() >= 0 && _stage.brightness() <= state.brightness);
        if (state.connected && state.brightness > 0) CHECK(_stage.brightness() > 0);
        if (_started && light > 0 && ms <= FrameMs) {
            CHECK(std::abs(now.opacity - before.opacity) <= OpacityStep);
            CHECK(std::abs(now.scale - before.scale) <= ScaleStep);
            CHECK(std::abs(now.dx - before.dx) <= SideStep);
            CHECK(std::abs(now.dy - before.dy) <= HeightStep);
        }
        if (_started && _stage.brightness() != light) ++commands;
        _last    = state;
        _started = true;
    }
    void run(uint32_t ms)
    {
        for (uint32_t at = 0; at < ms; at += FrameMs) frame();
    }
    // Until the idle time is this long.
    void idle(uint32_t ms)
    {
        while (state.now - _active < ms) frame();
    }
    // A press that starts nothing.
    void tap()
    {
        touched = true;
        frame();
        touched = false;
    }
    // Frames until the app may close.
    int leave(uint32_t ms = FrameMs)
    {
        state.leaving = true;
        for (int count = 1;; ++count) {
            frame(ms);
            if (_stage.closed()) {
                CHECK(picture().opacity == 0.0f);
                return count;
            }
            CHECK(count * ms < Second);
        }
    }

    Frame picture() const
    {
        return _stage.frame();
    }
    int brightness() const
    {
        return _stage.brightness();
    }
    bool closed() const
    {
        return _stage.closed();
    }

private:
    talk::Stage _stage;
    State _last;
    uint32_t _active = 0;
    bool _started    = false;
};

Screen opened(Mode mode = Mode::Muted, bool connected = true, int brightness = 80)
{
    Screen screen;
    screen.state.mode       = mode;
    screen.state.connected  = connected;
    screen.state.brightness = brightness;
    screen.run(Second);
    return screen;
}

bool still(const Frame& a, const Frame& b)
{
    return a.opacity == b.opacity && a.scale == b.scale && a.dx == b.dx && a.dy == b.dy;
}

void opensFromBlack()
{
    Screen screen;
    screen.frame();
    CHECK(screen.picture().opacity == 0.0f);
    CHECK(screen.brightness() == 80);
    uint32_t at = 0;
    for (float last = 0.0f; screen.picture().opacity < 0.98f; last = screen.picture().opacity) {
        screen.frame();
        at += FrameMs;
        CHECK(screen.picture().opacity > last);
        CHECK(!screen.closed());
    }
    CHECK(at > 200 && at <= talk::theme::OpenMs);
    screen.run(Second);
    CHECK(still(screen.picture(), Frame{}));
    CHECK(screen.commands == 0);
}

void leavesFromEveryPoint()
{
    // Whole life of the picture, with an error shake after the opening.
    for (const Mode mode : {Mode::Muted, Mode::Failed}) {
        for (int frames = 0; frames < 100; ++frames) {
            Screen screen;
            screen.state.mode = mode;
            for (int i = 0; i < frames; ++i) screen.frame();
            const float opacity = screen.picture().opacity;
            const int count     = screen.leave();
            CHECK(count * FrameMs <= talk::theme::LeaveMs + 2 * FrameMs);
            if (opacity == 0.0f) CHECK(count == 1);
            screen.run(200);
            CHECK(screen.closed() && screen.picture().opacity == 0.0f);
        }
    }
    // On a slow watch as well.
    for (const uint32_t ms : {1, 33, 50, 200}) {
        Screen screen = opened();
        screen.leave(ms);
    }
}

void leavesWhateverThePanelShows()
{
    for (const bool connected : {false, true}) {
        for (const int brightness : {0, 1, 10, 80, 100}) {
            for (uint32_t idle = 19 * Second; idle < 125 * Second; idle += 487) {
                Screen screen = opened(connected ? Mode::Muted : Mode::NotConnected, connected, brightness);
                screen.idle(idle);
                const int light = screen.brightness();
                const int count = screen.leave();
                if (light > 0) {
                    CHECK(screen.brightness() == light);  // Nothing lights up on the way out.
                } else {
                    // At once, and with enough light for the black picture to be painted.
                    CHECK(count == 1);
                    CHECK(screen.brightness() == std::min(1, brightness));
                }
            }
        }
    }
    // The button that leaves also wakes the panel.
    for (int frames = 0; frames < 20; ++frames) {
        Screen screen = opened(Mode::NotConnected, false);
        screen.idle(130 * Second);
        CHECK(screen.brightness() == 0);
        screen.touched = true;
        for (int i = 0; i < frames; ++i) screen.frame();
        screen.leave();
    }
}

void shakesOnceWhenItFails()
{
    for (const bool from_start : {true, false}) {
        Screen screen = from_start ? Screen() : opened();
        if (from_start) screen.state.mode = Mode::Failed;
        if (from_start) screen.frame();
        screen.state.mode = Mode::Failed;
        float left = 0.0f, right = 0.0f;
        for (uint32_t at = 0; at < 1500; at += FrameMs) {
            screen.frame();
            const Frame picture = screen.picture();
            if (picture.dx != 0.0f) CHECK(picture.opacity > 0.9f);  // It can be seen.
            left  = std::min(left, picture.dx);
            right = std::max(right, picture.dx);
        }
        CHECK(right > 4.0f && right < 7.0f);
        CHECK(left < -2.0f && left > -right);
        CHECK(screen.picture().dx == 0.0f);

        // Not again for buttons or a computer while it stays there. Less than one step of the drift.
        for (int i = 0; i < 40; ++i) {
            screen.touched         = i % 2;
            screen.state.connected = i % 3;
            screen.run(200);
            CHECK(screen.picture().dx == 0.0f);
        }
    }
}

void staysPutForEverythingElse()
{
    Screen screen       = opened();
    const Frame picture = screen.picture();
    for (const Mode mode : {Mode::Talking, Mode::Tail, Mode::Muted, Mode::Talking, Mode::HandsFree, Mode::Tail,
                            Mode::Talking, Mode::LetGo, Mode::Muted, Mode::NotConnected, Mode::Starting}) {
        screen.state.mode = mode;
        screen.touched    = mode == Mode::Talking || mode == Mode::LetGo;
        for (uint32_t at = 0; at < 800; at += FrameMs) {
            screen.frame();
            CHECK(still(screen.picture(), picture));
        }
    }
    screen.touched       = false;
    screen.state.mode    = Mode::Muted;
    screen.state.blocked = true;
    for (uint32_t at = 0; at < 2 * Second; at += FrameMs) {
        screen.frame();
        CHECK(still(screen.picture(), picture));
    }
}

// Lets the brightness go where it wants to and checks the way down.
void checkFadeDown(Screen& screen, int from, int to)
{
    std::vector<int> frames(101);  // For how many frames each percent was shown.
    CHECK(screen.brightness() == from);
    screen.commands = 0;
    int last        = from;
    for (uint32_t at = 0; at < PanelBrightness::FadeMs + 2 * FrameMs; at += FrameMs) {
        screen.frame();
        const int now = screen.brightness();
        CHECK(now <= last);
        // Never more than a small step for the eye, apart from the last one, which is as small as it can be.
        if (now < last && now > 0) CHECK(std::sqrt(last / 100.0f) - std::sqrt(now / 100.0f) < 0.05f);
        ++frames[now];
        last = now;
    }
    CHECK(last == to);
    CHECK(screen.commands <= from - to);  // No percent twice.
    if (to == 0) {
        // The larger the next step looks, the longer the wait before it.
        for (int percent = 1; percent + 1 < std::min(from, 5); ++percent) {
            CHECK(frames[percent] > 0 && frames[percent] >= frames[percent + 1]);
        }
    }
}

void checkWakeUp(Screen& screen, int to)
{
    screen.commands = 0;
    int last        = screen.brightness();
    screen.tap();
    if (to > 0) CHECK(screen.brightness() > 0);
    for (uint32_t at = FrameMs; at < 150; at += FrameMs) {
        CHECK(screen.brightness() >= last);
        last = screen.brightness();
        screen.frame();
    }
    CHECK(screen.brightness() >= to * 0.9f);
    screen.run(80);
    CHECK(screen.brightness() == to);
    CHECK(screen.commands <= 14);
}

void savesPower()
{
    for (int brightness = 0; brightness <= 100; ++brightness) {
        Screen plugged = opened(Mode::Muted, true, brightness);
        plugged.idle(PanelBrightness::ConnectedDimMs - FrameMs);
        const int readable = PanelBrightness::choose({.connected = true, .brightness = brightness, .idleMs = Hour});
        CHECK(readable >= std::min(brightness, 15) && readable <= std::max(15, brightness / 2));
        checkFadeDown(plugged, brightness, readable);
        plugged.commands = 0;
        plugged.run(10 * Minute);
        CHECK(plugged.brightness() == readable && plugged.commands == 0);
        checkWakeUp(plugged, brightness);

        Screen open_mic = opened(Mode::HandsFree, true, brightness);
        open_mic.idle(PanelBrightness::ConnectedDimMs - FrameMs);
        const int noticed = PanelBrightness::choose(
            {.mode = Mode::HandsFree, .connected = true, .brightness = brightness, .idleMs = Hour});
        CHECK(noticed >= std::min(brightness, 30) && noticed <= std::max(30, brightness * 2 / 3));
        if (brightness > 15) CHECK(noticed > readable);
        checkFadeDown(open_mic, brightness, noticed);
        checkWakeUp(open_mic, brightness);

        Screen battery = opened(Mode::NotConnected, false, brightness);
        battery.idle(PanelBrightness::BatteryDimMs - FrameMs);
        const int low = PanelBrightness::choose({.brightness = brightness, .idleMs = PanelBrightness::BatteryDimMs});
        CHECK(low <= 10 && low <= readable);
        if (brightness > 1) CHECK(low > 0 && low < brightness);
        checkFadeDown(battery, brightness, low);
        battery.idle(PanelBrightness::BatteryOffMs - FrameMs);
        checkFadeDown(battery, low, 0);
        battery.run(Minute);
        CHECK(battery.brightness() == 0);
        checkWakeUp(battery, brightness);
    }
}

void wakesFromTheMiddleOfAFade()
{
    for (uint32_t late = 0; late < PanelBrightness::FadeMs + 200; late += 100) {
        for (const uint32_t start : {PanelBrightness::BatteryDimMs, PanelBrightness::BatteryOffMs}) {
            Screen screen = opened(Mode::NotConnected, false);
            screen.idle(start + late);
            checkWakeUp(screen, 80);
        }
    }
}

void followsThePowerSource()
{
    // The app counts a change of mode as activity: full brightness, then the times for the battery.
    Screen screen = opened();
    screen.run(Hour);
    CHECK(screen.brightness() == 32);
    screen.state.mode      = Mode::NotConnected;
    screen.state.connected = false;
    screen.run(Second);
    CHECK(screen.brightness() == 80);
    screen.idle(PanelBrightness::BatteryDimMs - FrameMs);
    checkFadeDown(screen, 80, 10);

    // After a failure the mode does not change, so the idle time stays long. Off, but still as a fade.
    screen = opened(Mode::Failed);
    screen.run(Hour);
    CHECK(screen.brightness() == 32);
    screen.state.connected = false;
    checkFadeDown(screen, 32, 0);
    screen.state.connected = true;
    screen.frame();
    CHECK(screen.brightness() > 0);
    screen.run(300);
    CHECK(screen.brightness() == 32);
}

// A tap opens the microphone for hours, and the next one closes it.
void listensForHours()
{
    Screen screen     = opened();
    screen.touched    = true;
    screen.state.mode = Mode::Talking;
    screen.run(200);
    screen.touched    = false;
    screen.state.mode = Mode::HandsFree;
    screen.idle(PanelBrightness::ConnectedDimMs - FrameMs);
    checkFadeDown(screen, 80, 48);
    const Frame before = screen.picture();
    screen.run(Drift::StepMs);
    CHECK(!still(screen.picture(), before));  // The drift goes on.
    screen.commands = 0;
    screen.run(3 * Hour);
    CHECK(screen.brightness() == 48 && screen.commands == 0);

    // It ends with a tap, because the Mac app stops, or because the cable is pulled out.
    for (const Mode next : {Mode::Tail, Mode::Muted, Mode::NotConnected}) {
        Screen end          = screen;
        end.touched         = next == Mode::Tail;
        end.state.mode      = next;
        end.state.connected = next != Mode::NotConnected;
        end.run(250);
        CHECK(end.brightness() == 80);
        CHECK(still(end.picture(), screen.picture()));  // The picture does not move with the answer.
    }
}

void driftsSlowly()
{
    Screen screen = opened();
    std::set<std::pair<int, int>> places;
    Frame last        = screen.picture();
    uint32_t moved_at = 0;
    int steps         = 0;
    while (screen.state.now < 5 * Hour) {
        screen.frame();
        const Frame now = screen.picture();
        places.insert({int(now.dx), int(now.dy)});
        const float distance = std::abs(now.dx - last.dx) + std::abs(now.dy - last.dy);
        if (distance == 0.0f) continue;
        CHECK(distance == 1.0f);
        CHECK(std::hypot(now.dx, now.dy) < 4.5f && std::abs(now.dx) <= 3.0f && std::abs(now.dy) <= 3.0f);
        CHECK(screen.state.now - moved_at >= Drift::StepMs);
        moved_at = screen.state.now;
        last     = now;
        ++steps;
    }
    CHECK(steps > 890 && steps <= 900);
    CHECK(places.size() == 49);
}

void doesNotDriftWhileTalking()
{
    Screen screen = opened();
    screen.run(5 * Minute + 5 * Second);
    const Frame before = screen.picture();
    for (const Mode mode : {Mode::Talking, Mode::Tail}) {
        screen.state.mode = mode;
        for (uint32_t at = 0; at < Hour; at += FrameMs) {
            screen.frame();
            CHECK(still(screen.picture(), before));
        }
    }
    screen.state.mode = Mode::Muted;
    screen.run(Drift::StepMs);
    const Frame after = screen.picture();
    CHECK(std::abs(after.dx - before.dx) + std::abs(after.dy - before.dy) == 1.0f);

    // Nor in the first second after a press.
    for (int i = 0; i < 1000; ++i) {
        screen.tap();
        screen.run(900);
        CHECK(still(screen.picture(), after));
    }

    // Nor while the panel is off, so it does not come back in another place.
    screen                 = opened(Mode::NotConnected, false);
    screen.state.connected = false;
    screen.idle(PanelBrightness::BatteryOffMs + 4 * Second);
    const Frame off = screen.picture();
    screen.run(10 * Minute);  // Not close to a full round, which would end in the same place.
    screen.tap();
    CHECK(still(screen.picture(), off));
}

// Every state may change at any moment. Screen::frame() checks that nothing jumps.
void survivesAnything()
{
    std::mt19937 random(1);
    const auto chance = [&](int in) { return random() % in == 0; };
    for (int round = 0; round < 300; ++round) {
        Screen screen;
        screen.state.brightness = 10 + random() % 91;
        for (int i = 0; i < 1500; ++i) {
            if (chance(20)) screen.state.mode = Mode(random() % 8);
            if (chance(40)) screen.state.connected = !screen.state.connected;
            if (chance(40)) screen.state.blocked = !screen.state.blocked;
            if (chance(20)) screen.touched = !screen.touched;
            if (chance(80)) screen.state.leaving = !screen.state.leaving;
            screen.frame();
        }
        screen.leave();
    }
}

}  // namespace

int main()
{
    const auto run = [](const char* name, void (*test)()) {
        test();
        std::printf("ok  %s\n", name);
    };
    run("opens from black", opensFromBlack);
    run("leaves from every point", leavesFromEveryPoint);
    run("leaves whatever the panel shows", leavesWhateverThePanelShows);
    run("shakes once when it fails", shakesOnceWhenItFails);
    run("stays put for everything else", staysPutForEverythingElse);
    run("saves power at every setting", savesPower);
    run("wakes from the middle of a fade", wakesFromTheMiddleOfAFade);
    run("follows the power source", followsThePowerSource);
    run("listens for hours", listensForHours);
    run("drifts slowly", driftsSlowly);
    run("does not drift while talking", doesNotDriftWhileTalking);
    run("survives anything", survivesAnything);
    std::printf("All Stage tests passed\n");
    return 0;
}
