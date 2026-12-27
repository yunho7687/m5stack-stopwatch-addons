/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "scenario.h"
#include <algorithm>
#include <cmath>

using talk::Mode;

namespace preview {
namespace {

constexpr int OwnerBrightness   = 60;
constexpr uint32_t AlarmMs      = 1000;
constexpr uint32_t HourMs       = 60 * 60 * 1000;
constexpr uint32_t SparseStep60 = 3;  // 3/60 s = 50 ms.

// The microphone moves the picture.
bool is_heard(Mode mode)
{
    return mode == Mode::Muted || mode == Mode::Talking || mode == Mode::HandsFree || mode == Mode::Tail;
}

// Between -1 and 1, different on every frame, the same in every run.
float noise(uint32_t ms)
{
    uint32_t x = ms * 0x9E3779B1u;
    x ^= x >> 15;
    x *= 0x85EBCA77u;
    x ^= x >> 13;
    return (x & 0xFFFF) / 32767.5f - 1.0f;
}

// Syllables of about 200 ms with pauses between the words. The meter reads new peaks on every frame, so it is rough.
float speech(uint32_t ms)
{
    const float t        = ms / 1000.0f;
    const float syllable = std::fabs(std::sin(t * 15.7f + std::sin(t * 3.1f)));
    const float word     = std::clamp(0.7f + 1.6f * std::sin(t * 4.3f + 0.6f * std::sin(t * 1.7f)), 0.0f, 1.0f);
    return std::clamp(0.08f + word * (0.25f + 0.55f * syllable) + 0.06f * noise(ms), 0.0f, 1.0f);
}

float level(Voice voice, uint32_t ms)
{
    switch (voice) {
        case Voice::Silence:
            return 0.0f;
        case Voice::Soft:
            return 0.25f + 0.04f * noise(ms);
        case Voice::Loud:
            return 0.93f + 0.07f * noise(ms);
        case Voice::Speech:
            return speech(ms);
        case Voice::Meeting:  // Somebody speaks for a third of the time; the room is never quite silent.
            return ms % 60000 < 20000 ? speech(ms) : 0.04f + 0.03f * noise(ms);
    }
    return 0.0f;
}

std::vector<Scenario> make_scenarios()
{
    constexpr auto Starting     = Mode::Starting;
    constexpr auto Failed       = Mode::Failed;
    constexpr auto NotConnected = Mode::NotConnected;
    constexpr auto Muted        = Mode::Muted;
    constexpr auto Talking      = Mode::Talking;
    constexpr auto HandsFree    = Mode::HandsFree;
    constexpr auto Tail         = Mode::Tail;
    constexpr auto LetGo        = Mode::LetGo;

    std::vector<Scenario> all;
    const auto add = [&all](const char* name, std::vector<Step> steps, uint32_t end, Voice voice = Voice::Speech) {
        all.push_back({name, std::move(steps), end, voice});
    };

    // Every state on its own.
    add("starting", {{0, Starting, false}}, 3000);
    add("not-connected", {{0, NotConnected, false}}, 3000);
    add("muted-no-app", {{0, Muted, false}}, 3000);
    add("muted", {{0, Muted}}, 4000);
    add("muted-blocked", {{0, Muted, false, true}}, 3000);
    add("talking-silence", {{0, Talking}}, 3000, Voice::Silence);
    add("talking-soft", {{0, Talking}}, 3000, Voice::Soft);
    add("talking-loud", {{0, Talking}}, 3000, Voice::Loud);
    add("talking-speech", {{0, Talking}}, 5000);
    add("hands-free-silence", {{0, HandsFree}}, 3000, Voice::Silence);
    add("hands-free-speech", {{0, HandsFree}}, 5000);
    add("tail", {{0, Tail}}, 2000);
    add("let-go", {{0, LetGo}}, 3000);
    add("failed", {{0, Failed, false}}, 3000);

    // Changes that the app can make.
    add("open-to-muted", {{0, Starting, false}, {800, Muted, false}, {1500, Muted}}, 3500);
    add("open-to-not-connected", {{0, Starting, false}, {1500, NotConnected, false}}, 3500);
    add("plug-and-unplug", {{0, NotConnected, false}, {800, Muted, false}, {2300, NotConnected, false}}, 4300);
    add("app-starts-and-stops", {{0, Muted, false}, {800, Muted}, {2300, Muted, false}}, 4300);
    {
        // An app that closes the microphone and opens it again at once, and then stays, first gone, then there.
        Scenario flap{"app-flapping", {{0, Muted}}, 6500};
        for (uint32_t at = 1000; at < 2500; at += 300) {
            flap.steps.push_back({at, Muted, false});
            flap.steps.push_back({at + 150, Muted});
        }
        flap.steps.push_back({2500, Muted, false});
        flap.steps.push_back({4500, Muted});
        all.push_back(flap);
    }
    add("hold", {{0, Muted}, {800, Talking}, {3300, Tail}, {3500, Muted}}, 5500);
    add("hold-silence", {{0, Muted}, {800, Talking}, {1800, Tail}, {2000, Muted}}, 4000, Voice::Silence);
    add("tap", {{0, Muted}, {800, HandsFree}, {3300, Muted}}, 5500);
    add("tap-silence", {{0, Muted}, {800, HandsFree}, {1800, Muted}}, 4000, Voice::Silence);
    add("hands-free-app-stops", {{0, Muted}, {600, HandsFree}, {2300, Muted, false}}, 4300);
    add("hands-free-unplugged", {{0, Muted}, {600, HandsFree}, {2300, NotConnected, false}}, 4300);
    add("talking-app-stops", {{0, Muted}, {600, Talking}, {2300, Muted, false}}, 4300);
    add("talking-unplugged", {{0, Muted}, {600, Talking}, {2300, NotConnected, false}}, 4300);
    add("tail-app-stops", {{0, Muted}, {600, Talking}, {1600, Tail}, {1700, Muted, false}}, 3700);
    add("tail-unplugged", {{0, Muted}, {600, Talking}, {1600, Tail}, {1700, NotConnected, false}}, 3700);
    // The watch waits for 3 minutes before it lets go.
    add("stuck-button", {{0, Muted}, {600, Talking}, {2600, LetGo}, {4600, Muted}}, 6600);
    add("let-go-unplugged",
        {{0, Muted}, {600, Talking}, {1600, LetGo}, {2600, NotConnected, false}, {3600, LetGo}, {4600, Muted}}, 6600);
    add("blocked", {{0, Muted, false}, {800, Muted, false, true}, {2800, Muted, false}}, 4800);
    add("blocked-app-starts", {{0, Muted, false}, {800, Muted, false, true}, {1600, Muted}}, 3600);
    add("blocked-unplugged", {{0, Muted, false}, {800, Muted, false, true}, {1600, NotConnected, false}}, 3600);
    add("battery",
        {{.at = 0, .mode = Muted, .battery = 100},
         {.at = 1000, .mode = Muted, .battery = 99},
         {.at = 2000, .mode = Muted, .battery = 20},
         {.at = 3000, .mode = Muted, .battery = 9},
         {.at = 4000, .mode = Muted, .battery = 0}},
        6000);
    add("alarm-while-talking", {{0, Muted}, {600, Talking}, {.at = 2600, .mode = Muted, .alarm = true}}, 5600);

    add("hold-in-hands-free", {{0, Muted}, {600, HandsFree}, {2000, Talking}, {4000, Tail}, {4200, Muted}}, 6200);

    // Under a press, before it is a tap or a hold.
    const auto pressed = [](uint32_t at, Mode mode, bool listening = true) {
        return Step{.at = at, .mode = mode, .listening = listening, .pressing = true};
    };
    add("press-tap-50", {{0, Muted}, pressed(800, Muted), {850, HandsFree}}, 3000);
    add("press-tap-190", {{0, Muted}, pressed(800, Muted), {990, HandsFree}}, 3200);
    add("press-hold", {{0, Muted}, pressed(800, Muted), {1000, Talking}, {2600, Tail}, {2800, Muted}}, 4800);
    add("press-cancel", {{0, Muted}, pressed(800, Muted), {950, Muted}}, 2900);
    add("press-leave", {{0, Muted}, pressed(800, Muted), {950, Muted}, {1450, Muted, true, false, true}}, 2650);
    add("press-blocked", {{0, Muted, false}, pressed(800, Muted, false), {1000, Muted, false, true}}, 3000);
    add("listening-tap-50", {{0, HandsFree}, pressed(1500, HandsFree), {1550, Muted}}, 3500);
    add("listening-tap-190", {{0, HandsFree}, pressed(1500, HandsFree), {1690, Muted}}, 3700);
    add("listening-hold", {{0, HandsFree}, pressed(1500, HandsFree), {1700, Talking}, {3300, Tail}, {3500, Muted}},
        5500);
    add("listening-cancel", {{0, HandsFree}, pressed(1500, HandsFree), {1650, HandsFree}}, 3600);

    // A finger on the screen. Hints last for 2 s.
    const auto rest = [](uint32_t at, Mode mode, bool hints = true, float lift = 0.0f) {
        return Step{.at = at, .mode = mode, .hints = hints, .follows = true, .from = lift, .to = lift};
    };
    const auto slide = [](uint32_t at, Mode mode, float from, float to, uint32_t way, bool hints = true) {
        return Step{.at = at, .mode = mode, .hints = hints, .follows = true, .from = from, .to = to, .way = way};
    };
    const auto gone = [](uint32_t at, Mode mode) { return Step{.at = at, .mode = mode, .hints = true}; };
    add("touch-muted", {{0, Muted}, rest(800, Muted), gone(900, Muted), {2800, Muted}}, 4400);
    add("touch-listening", {{0, HandsFree}, rest(800, HandsFree), gone(900, HandsFree), {2800, HandsFree}}, 4400,
        Voice::Silence);
    add("rest-muted", {{0, Muted}, rest(800, Muted), rest(2800, Muted, false), {4000, Muted}}, 5600);
    add("rest-listening", {{0, HandsFree}, rest(800, HandsFree), rest(2800, HandsFree, false), {4000, HandsFree}},
        5600);
    add("slide-up",
        {{0, Muted},
         rest(800, Muted),
         slide(900, Muted, 0, 1.0f, 250),
         rest(1150, Talking, false, 1.0f),
         {2600, Tail},
         {2800, Muted}},
        4800);
    add("slide-back",
        {{0, HandsFree},
         slide(800, HandsFree, 0, 1.0f, 250),
         rest(1050, Talking, false, 1.0f),
         slide(2000, Talking, 1.0f, 0.62f, 200, false),
         slide(2200, HandsFree, 0.62f, -1.0f, 300),
         rest(2500, Muted, false, -1.0f),
         {3300, Muted}},
        4800);
    add("slide-up-slowly",
        {{0, Muted}, rest(800, Muted), slide(900, Muted, 0, 0.93f, 700), {1600, Talking}, {2600, Tail}, {2800, Muted}},
        4800);
    add("slide-up-no-app",
        {{.at = 0, .mode = Muted, .listening = false},
         {.at = 800, .mode = Muted, .listening = false, .hints = true, .follows = true, .to = 0.93f, .way = 250},
         {.at = 1050, .mode = Muted, .listening = false, .blocked = true},
         {.at = 3050, .mode = Muted, .listening = false}},
        5000);
    add("slide-down", {{0, Muted}, rest(800, Muted), slide(900, Muted, 0, -0.93f, 250), {1150, HandsFree}}, 3500);
    add("listening-slide-up",
        {{0, HandsFree},
         rest(800, HandsFree),
         slide(900, HandsFree, 0, 0.93f, 250),
         {1150, Talking},
         {2600, Tail},
         {2800, Muted}},
        4800);
    add("listening-slide-down",
        {{0, HandsFree}, rest(800, HandsFree), slide(900, HandsFree, 0, -0.93f, 250), {1150, Muted}}, 3500);
    add("flick-down", {{0, Muted}, slide(800, Muted, 0, -0.5f, 60), {860, HandsFree}}, 3000);
    add("flick-up", {{0, Muted}, slide(800, Muted, 0, 0.6f, 70), gone(870, Muted), {2870, Muted}}, 4500);
    add("half-up",
        {{0, Muted}, slide(800, Muted, 0, 0.5f, 200), rest(1000, Muted, true, 0.5f), gone(1300, Muted), {3000, Muted}},
        4700);
    add("half-down",
        {{0, HandsFree},
         slide(800, HandsFree, 0, -0.5f, 200),
         rest(1000, HandsFree, true, -0.5f),
         gone(1300, HandsFree),
         {3000, HandsFree}},
        4700, Voice::Silence);
    add("up-and-down",
        {{0, Muted},
         slide(800, Muted, 0, 0.8f, 200),
         slide(1000, Muted, 0.8f, -0.8f, 350),
         slide(1350, Muted, -0.8f, 0.3f, 200),
         gone(1550, Muted),
         {3550, Muted}},
        5100);
    // The finger takes the slider again while it is still on its way back.
    add("slide-again",
        {{0, Muted},
         slide(800, Muted, 0, 0.8f, 150),
         gone(950, Muted),
         slide(1050, Muted, 0, -0.93f, 150),
         {1200, HandsFree},
         slide(1300, HandsFree, 0, 0.93f, 150),
         {1450, Talking},
         {1600, Tail},
         slide(1650, Tail, 0, -0.93f, 120),
         {1770, HandsFree}},
        4000);
    add("slide-and-leave", {{0, Muted}, slide(800, Muted, 0, 0.7f, 200), {1000, Muted, true, false, true}}, 2200);
    add("slide-unplugged", {{0, Muted}, slide(800, Muted, 0, 0.7f, 200), {1000, NotConnected, false}}, 3000);

    // Interruptions.
    add("tap-in-tail", {{0, Muted}, {600, Talking}, {1600, Tail}, {1750, HandsFree}, {2900, Muted}}, 4900);
    add("tap-after-hands-free", {{0, Muted}, {600, HandsFree}, {1800, Muted}, {1880, HandsFree}}, 4300);
    for (const uint32_t half : {50, 90}) {
        // Taps: on, off, on, off.
        Scenario mash{"mash-" + std::to_string(half), {{0, Muted}}, 0, Voice::Silence};
        uint32_t at = 600;
        for (int i = 0; i < 8; ++i, at += 4 * half) {
            mash.steps.push_back({at, HandsFree});
            mash.steps.push_back({at + 2 * half, Muted});
        }
        mash.end = at + 2200;
        all.push_back(mash);
    }
    {
        Scenario flap{"plug-flapping", {{0, NotConnected, false}}, 0};
        uint32_t at = 600;
        for (int i = 0; i < 12; ++i, at += 130) {
            flap.steps.push_back({at, Muted, false});
            flap.steps.push_back({at + 70, NotConnected, false});
        }
        flap.steps.push_back({at, Muted, false});
        flap.end = at + 2000;
        all.push_back(flap);
    }
    add("open-flapping",
        {{0, Starting, false},
         {100, Muted, false},
         {180, Starting, false},
         {260, Muted, false},
         {320, Muted},
         {400, Starting, false},
         {1500, NotConnected, false}},
        3500);

    // Leaving closes the microphone at once, so it goes through Muted.
    add("leave-muted", {{0, Muted}, {1000, Muted, true, false, true}}, 2200);
    add("leave-not-connected", {{0, NotConnected, false}, {1000, NotConnected, false, false, true}}, 2200);
    add("leave-failed", {{0, Failed, false}, {1000, Failed, false, false, true}}, 2200);
    add("leave-while-opening", {{0, Starting, false}, {120, Starting, false, false, true}}, 1320);
    add("leave-on-first-frames", {{0, Muted}, {17, Muted, true, false, true}}, 1220);
    add("leave-talking", {{0, Muted}, {600, Talking}, {1600, Muted, true, false, true}}, 2800, Voice::Silence);
    add("leave-hands-free", {{0, Muted}, {600, HandsFree}, {1600, Muted, true, false, true}}, 2800);
    add("leave-tail", {{0, Muted}, {600, Talking}, {1600, Tail}, {1650, Muted, true, false, true}}, 2850);
    add("leave-let-go", {{0, Muted}, {600, Talking}, {1600, LetGo}, {2600, LetGo, true, false, true}}, 3800);
    add("leave-blocked", {{0, Muted, false}, {600, Muted, false, true}, {1100, Muted, false, true, true}}, 2300);
    add("leave-and-unplug", {{0, Muted}, {1000, Muted, true, false, true}, {1080, NotConnected, false, false, true}},
        2280);

    // Hours. The press at the end shows that the screen wakes up well.
    const auto add_long = [&all](const char* name, std::vector<Step> steps, uint32_t minutes, Voice voice) {
        const uint32_t length = minutes * (HourMs / 60);
        for (auto& step : steps) {
            if (step.at > 0) step.at += length;
        }
        all.push_back({name, steps, length + 2500, voice, 5000, length - 1000});
    };
    add_long("hour-muted", {{0, Muted}, {100, Talking}, {600, Tail}, {800, Muted}}, 60, Voice::Speech);
    add_long("hour-hands-free", {{0, HandsFree}, {100, Muted}}, 60, Voice::Meeting);
    add_long("minutes-not-connected", {{0, NotConnected, false}, {100, Muted, false}, {900, Muted}}, 10, Voice::Speech);
    return all;
}

}  // namespace

const std::vector<Scenario>& scenarios()
{
    static const std::vector<Scenario> all = make_scenarios();
    return all;
}

bool Script::next(bool smooth)
{
    const uint32_t last = _state.now;
    _step_begins        = !_started;
    _at_60fps           = true;
    if (_started) {
        const bool sparse = last >= _scenario.sparse_from && last < _scenario.sparse_until && !smooth;
        _sixtieths += sparse ? SparseStep60 : 1;
        _at_60fps = !sparse;
    }
    _started     = true;
    uint32_t now = _sixtieths * 1000 / 60;
    while (_index + 1 < _scenario.steps.size() && _scenario.steps[_index + 1].at <= now) {
        ++_index;
        _step_begins = true;
    }
    if (_step_begins) {
        if (step().alarm) {
            _skipped_ms += AlarmMs;
            _at_60fps = false;
        }
        _step_time = now + _skipped_ms;
    }
    if (now >= _scenario.end) return false;
    now += _skipped_ms;

    const Mode mode  = step().mode;
    const bool heard = is_heard(mode);
    const bool held  = mode == Mode::Talking || mode == Mode::LetGo;
    const float way  = step().way > 0 ? std::min(1.0f, float(now - _step_time) / step().way) : 1.0f;
    _state           = {
                  .mode      = mode,
                  .leaving   = step().leaving,
                  .connected = mode != Mode::Starting && mode != Mode::NotConnected && mode != Mode::Failed,
                  .listening = step().listening,
                  .blocked   = step().blocked,
                  .pressing  = step().pressing,
                  .slide     = {.hints = step().hints, .follows = step().follows, .lift = std::lerp(step().from, step().to, way)},
                  .level     = heard ? level(_scenario.voice, now) : 0.0f,
                  .battery   = step().battery,
                  .brightness = OwnerBrightness,
                  .now        = now,
                  .idleMs     = held ? 0 : now - _step_time,
    };
    return true;
}

const char* mode_name(Mode mode)
{
    switch (mode) {
        case Mode::Starting:
            return "Starting";
        case Mode::Failed:
            return "Failed";
        case Mode::NotConnected:
            return "NotConnected";
        case Mode::Muted:
            return "Muted";
        case Mode::Talking:
            return "Talking";
        case Mode::HandsFree:
            return "HandsFree";
        case Mode::Tail:
            return "Tail";
        case Mode::LetGo:
            return "LetGo";
    }
    return "?";
}

}  // namespace preview
