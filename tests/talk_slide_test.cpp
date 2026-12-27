/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Runs on the computer:
//   clang++ -std=c++20 -Wall -Wextra -Imain tests/talk_slide_test.cpp main/apps/app_talk/model/talk_input.cpp \
//       main/apps/app_talk/model/talk_slide.cpp main/apps/app_talk/model/talk_session.cpp -o /tmp/talk_slide_test && \
//       /tmp/talk_slide_test
#include "talk_watch.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <utility>

using model::TalkSlide;

namespace {

constexpr int Middle         = 233;
constexpr uint32_t ReleaseMs = TalkSlide::ReleaseMs;
constexpr uint32_t MinuteMs  = 60 * 1000;
constexpr Phase Off          = Phase::Off;
constexpr Phase Talking      = Phase::Talking;
constexpr Phase Listening    = Phase::HandsFree;
constexpr Phase LetGo        = Phase::LetGo;

struct Hand : Watch {
    explicit Hand(bool settle = true) : Watch(settle)
    {
        raw.x = raw.y = Middle;
    }
    const TalkSlide& slider() const
    {
        return controls.slide();
    }
    void touch(int y = Middle)
    {
        raw.touch = true;
        raw.x     = Middle;
        raw.y     = y;
        run(StepMs);
    }
    // Where the picture has the slider: 1 is the upper end.
    float shown() const
    {
        return slider().follows() ? (slider().middle() - raw.y) / TalkSlide::TravelPx : 0.0f;
    }
    // Moves the finger in a straight line. Up is positive.
    void move(int up, uint32_t ms, int right = 0)
    {
        const int x = raw.x;
        const int y = raw.y;
        for (uint32_t t = StepMs; t <= ms; t += StepMs) {
            raw.x = x + int(std::lround(float(right) * t / ms));
            raw.y = y - int(std::lround(float(up) * t / ms));
            run(StepMs);
        }
    }
    void lift()
    {
        raw.touch = false;
        run(StepMs);
    }
    // Everything that the owner can hear or feel.
    int signals() const
    {
        return starts + ends + pulses;
    }
    void forget()
    {
        starts = ends = pulses = events = 0;
        talked                          = false;
    }
};

/* -------------------------------- The table -------------------------------- */
enum class From { Muted, Listening, Tail, NoApp, HeldButton, LimitOfButton };
enum class Effect { None, Up, Down };

struct Action {
    const char* name;
    Effect effect;
    void (*play)(Hand&);  // Ends with the finger as it is before the release, if it is still there.
};

constexpr Action Actions[] = {
    {"tap", Effect::None,
     [](Hand& h) {
         h.touch();
         h.run(80);
     }},
    {"touch for 5 s", Effect::None,
     [](Hand& h) {
         h.touch();
         h.run(5000);
     }},
    {"half up", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(45, 150);
     }},
    {"half down", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(-45, 200);
         h.run(150);
     }},
    {"almost up", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(78, 200);
     }},
    {"almost down, then still", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(-78, 200);
         h.run(150);
     }},
    {"flick up", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(60, 50);
         h.lift();
     }},
    {"flick down", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(-60, 50);
         h.lift();
     }},
    {"sideways", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(5, 200, 150);
     }},
    {"sideways, quick, and off", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(-10, 60, 200);
         h.lift();
     }},
    {"half up and back", Effect::None,
     [](Hand& h) {
         h.touch();
         h.move(65, 150);
         h.move(-65, 150);
     }},
    {"half up and down, twice", Effect::None,
     [](Hand& h) {
         h.touch();
         for (int i = 0; i < 2; ++i) {
             h.move(60, 90);
             h.move(-120, 180);
             h.move(60, 90);
         }
     }},
    {"trembling", Effect::None,
     [](Hand& h) {
         h.touch();
         for (int i = 0; i < 40; ++i) {
             h.move(7, 25);
             h.move(-7, 25);
         }
     }},
    {"slowly up", Effect::None,
     [](Hand& h) {
         h.touch(420);
         h.move(380, 14000);
     }},
    {"slowly down", Effect::None,
     [](Hand& h) {
         h.touch(40);
         h.move(-380, 14000);
     }},
    {"up in steps", Effect::None,
     [](Hand& h) {
         h.touch(420);
         for (int i = 0; i < 6; ++i) {
             h.move(50, 100);
             h.run(1000);
         }
     }},
    {"another finger", Effect::None,
     [](Hand& h) {
         h.touch(400);
         h.run(300);
         h.touch(100);
         h.run(300);
     }},

    {"up", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 200);
     }},
    {"up, quickly", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 45);
     }},
    {"up, calmly", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 1500);
     }},
    {"up from low", Effect::Up,
     [](Hand& h) {
         h.touch(440);
         h.move(80, 200);
     }},
    {"up and off the glass", Effect::Up,
     [](Hand& h) {
         h.touch(80);
         h.move(80, 150);
         h.run(300);
     }},
    {"up, slanting", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 200, 90);
     }},
    {"up after a minute", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.run(MinuteMs);
         h.move(90, 200);
     }},
    {"up after half down", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(-50, 150);
         h.move(140, 250);
     }},
    {"up and a little back", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 200);
         h.move(-24, 100);
         h.run(500);
     }},
    {"up and drifting back", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 200);
         h.move(-200, 8000);
     }},
    {"up, further and sideways", Effect::Up,
     [](Hand& h) {
         h.touch(400);
         h.move(90, 150);
         h.move(200, 300, 100);
         h.move(0, 300, -200);
         h.move(-25, 100);
     }},
    {"up with a light touch", Effect::Up,
     [](Hand& h) {
         h.touch();
         h.move(90, 200);
         for (int i = 0; i < 20; ++i) {
             h.raw.touch = false;
             h.run(ReleaseMs - StepMs);
             h.raw.touch = true;
             h.run(30);
         }
     }},

    {"down", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.move(-90, 200);
     }},
    {"down, quickly", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.move(-90, 45);
     }},
    {"down, calmly", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.move(-90, 1500);
     }},
    {"down after a minute", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.run(MinuteMs);
         h.move(-90, 200);
     }},
    {"down after half up", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.move(50, 150);
         h.move(-140, 250);
     }},
    {"down, and stays for a minute", Effect::Down,
     [](Hand& h) {
         h.touch();
         h.move(-90, 200);
         h.run(MinuteMs);
     }},
};

struct Row {
    From from;
    Effect effect;
    Phase during;  // Before the release.
    Phase after;   // Long after it.
    int starts;
    int ends;
    int pulses;
};

constexpr Row Rows[] = {
    {From::Muted, Effect::None, Off, Off, 0, 0, 0},
    {From::Muted, Effect::Up, Talking, Off, 1, 1, 1},
    {From::Muted, Effect::Down, Listening, Listening, 1, 0, 1},

    {From::Listening, Effect::None, Listening, Listening, 0, 0, 0},
    {From::Listening, Effect::Up, Talking, Off, 1, 1, 1},
    {From::Listening, Effect::Down, Off, Off, 0, 1, 1},

    // The end cue of the tail comes unless the slide is faster.
    {From::Tail, Effect::None, Off, Off, 0, 1, 0},
    {From::Tail, Effect::Up, Talking, Off, 1, 2, 1},
    {From::Tail, Effect::Down, Listening, Listening, 1, 1, 1},

    {From::NoApp, Effect::None, Off, Off, 0, 0, 0},
    {From::NoApp, Effect::Up, Off, Off, 0, 0, 0},
    {From::NoApp, Effect::Down, Off, Off, 0, 0, 0},

    // During push-to-talk with a button, the screen does nothing.
    {From::HeldButton, Effect::None, Talking, Talking, 0, 0, 0},
    {From::HeldButton, Effect::Up, Talking, Talking, 0, 0, 0},
    {From::HeldButton, Effect::Down, Talking, Talking, 0, 0, 0},
    {From::LimitOfButton, Effect::None, LetGo, LetGo, 0, 0, 0},
    {From::LimitOfButton, Effect::Up, LetGo, LetGo, 0, 0, 0},
    {From::LimitOfButton, Effect::Down, LetGo, LetGo, 0, 0, 0},
};

void enter(Hand& hand, From from)
{
    switch (from) {
        case From::Muted:
            break;
        case From::Listening:
            hand.press(&TalkControls::Raw::blue, 100);
            hand.run(500);
            CHECK(hand.phase() == Listening);
            break;
        case From::Tail:
            hand.press(&TalkControls::Raw::blue, 1000);
            hand.run(20);
            CHECK(hand.phase() == Phase::Tail);
            break;
        case From::NoApp:
            hand.listening = false;
            hand.run(100);
            break;
        case From::HeldButton:
        case From::LimitOfButton:
            hand.raw.blue = true;
            hand.run(from == From::HeldButton ? 1000 : TalkSession::LimitMs + 100);
            CHECK(hand.phase() == (from == From::HeldButton ? Talking : LetGo));
            break;
    }
    hand.forget();
}

void check(const Row& row, const Action& action)
{
    Hand hand;
    enter(hand, row.from);
    const bool by_button = row.from == From::HeldButton || row.from == From::LimitOfButton;
    action.play(hand);
    // A finger that has gone already, or a tail that is still running.
    const bool quick = row.from == From::Tail && hand.phase() == Phase::Tail;
    if (hand.phase() != row.during && !quick) {
        std::printf("from %d, %s: phase %d before the release\n", int(row.from), action.name, int(hand.phase()));
        std::exit(1);
    }
    CHECK(!hand.slider().holding() || row.effect == Effect::Up);
    CHECK(row.from != From::NoApp || row.effect == Effect::None || hand.session.blocked() || hand.raw.touch);
    hand.lift();
    hand.run(1500);
    const bool ends = hand.ends == row.ends || (row.from == From::Tail && hand.ends == row.ends - 1);
    if (hand.phase() != row.after || hand.starts != row.starts || !ends || hand.pulses != row.pulses) {
        std::printf("from %d, %s: phase %d, starts %d, ends %d, pulses %d\n", int(row.from), action.name,
                    int(hand.phase()), hand.starts, hand.ends, hand.pulses);
        std::exit(1);
    }
    CHECK(hand.open == (row.after == Listening || row.after == Talking));
    CHECK(hand.talked ==
          (by_button ? row.from == From::HeldButton : row.effect == Effect::Up && row.from != From::NoApp));
    CHECK(!hand.slider().holding() && !hand.slider().follows() && hand.shown() == 0.0f);

    // Whatever happened, the next slide works.
    hand.raw.blue  = false;
    hand.listening = true;
    hand.run(3000);
    if (hand.phase() == Listening) {
        hand.touch();
        hand.move(-90, 200);
        hand.lift();
        hand.run(1000);
    }
    CHECK(hand.phase() == Off);
    hand.touch();
    hand.move(90, 200);
    CHECK(hand.phase() == Talking && hand.open);
}

void every_action_in_every_state()
{
    static_assert(std::size(Rows) == 6 * 3);
    for (const Row& row : Rows) {
        for (const Action& action : Actions) {
            if (action.effect == row.effect) check(row, action);
        }
    }
}

/* ------------------------------ Hold to talk ------------------------------ */
void it_starts_at_the_end_and_stops_with_the_finger()
{
    Hand hand;
    hand.step = 1;
    hand.touch();
    int way = 0;
    while (hand.phase() == Off) {
        CHECK(hand.signals() == 0 && !hand.open && ++way <= int(TalkSlide::TravelPx));
        --hand.raw.y;
        hand.run(1);
    }
    CHECK(way == int(TalkSlide::TravelPx));
    CHECK(hand.phase() == Talking && hand.starts == 1 && hand.pulses == 1 && hand.open == OpensAtOnce);
    hand.run(2000);
    CHECK(hand.open);
    hand.raw.touch = false;
    hand.run(ReleaseMs - 1);
    CHECK(hand.phase() == Talking);
    hand.run(2);
    CHECK(hand.phase() == Phase::Tail && hand.open);
    hand.run(TalkSession::TailMs + 5);
    CHECK(hand.phase() == Off && !hand.open && hand.ends == 1 && hand.pulses == 1);
}

void the_sound_goes_on_from_listening()
{
    Hand hand;
    enter(hand, From::Listening);
    const uint32_t before = hand.opened_ms;
    const uint32_t from   = hand.raw.now;
    hand.touch();
    hand.move(90, 200);
    hand.run(3000);
    CHECK(hand.phase() == Talking && hand.starts == 1 && hand.aligns == 1);
    if (OpensAtOnce) CHECK(hand.opened_ms - before == hand.raw.now - from);
}

void it_ends_after_three_minutes()
{
    Hand hand;
    hand.touch();
    hand.move(90, 200);
    hand.run(TalkSession::LimitMs + 100);
    CHECK(hand.phase() == LetGo && !hand.open && hand.ends == 1);
    hand.lift();
    hand.run(500);
    CHECK(hand.phase() == Off && hand.starts == 1 && hand.ends == 1);
}

void a_lost_contact_is_no_release()
{
    for (uint32_t gap = StepMs; gap <= 2 * ReleaseMs; gap += StepMs) {
        Hand hand;
        hand.touch();
        hand.move(90, 200);
        hand.run(1000);
        hand.raw.touch = false;
        hand.run(gap);
        hand.touch(300);
        hand.run(1000);
        CHECK((hand.phase() == Talking) == (gap < ReleaseMs) && hand.starts == 1);
    }
}

/* ------------------------------- Taking back ------------------------------- */
constexpr int Travel = TalkSlide::TravelPx;
constexpr int Back   = TalkSlide::BackPx;

struct Step {
    int up;       // Pixels.
    Phase phase;  // Afterwards.
    int starts, ends, pulses;
};

void check_path(From from, std::initializer_list<Step> path, Phase after)
{
    Hand hand;
    enter(hand, from);
    hand.touch();
    int number = 0;
    for (const Step& step : path) {
        hand.forget();
        hand.move(step.up, 150);
        hand.run(300);  // The tail is over.
        if (hand.phase() != step.phase || hand.starts != step.starts || hand.ends != step.ends ||
            hand.pulses != step.pulses) {
            std::printf("from %d, step %d: phase %d, starts %d, ends %d, pulses %d\n", int(from), number,
                        int(hand.phase()), hand.starts, hand.ends, hand.pulses);
            std::exit(1);
        }
        ++number;
    }
    hand.lift();
    hand.run(1000);
    CHECK(hand.phase() == after);
}

void every_switch_can_be_taken_back()
{
    for (const From from : {From::Muted, From::Listening}) {
        const bool listens = from == From::Listening;
        const Phase before = listens ? Listening : Off;
        const Phase other  = listens ? Off : Listening;
        const Step up{Travel, Talking, 1, 0, 1};
        const Step up_back{-Back, before, listens, !listens, 1};
        const Step up_again{Back, Talking, 1, 0, 1};
        const Step down{-Travel, other, !listens, listens, 1};
        const Step down_back{Back, before, listens, !listens, 1};
        const Step down_again{-Back, other, !listens, listens, 1};
        check_path(from, {up}, Off);
        check_path(from, {down}, other);
        check_path(from, {up, up_back}, before);
        check_path(from, {down, down_back}, before);
        check_path(from, {up, up_back, up_again, up_back, up_again}, Off);
        check_path(from, {down, down_back, down_again, down_back}, before);
        // Less than it takes: nothing.
        check_path(from, {up, {-Back + 6, Talking, 0, 0, 0}, {Back - 6, Talking, 0, 0, 0}}, Off);
        check_path(from, {up, up_back, {10, before, 0, 0, 0}, {-10, before, 0, 0, 0}}, before);
        // On to the other end.
        Step across = down;
        across.up   = -(2 * Travel - Back);
        check_path(from, {up, up_back, across, down_back}, before);
        across    = up;
        across.up = 2 * Travel - Back;
        check_path(from, {down, down_back, across, up_back}, before);
    }
}

void one_slide_goes_from_end_to_end()
{
    for (const From from : {From::Muted, From::Listening}) {
        for (const uint32_t ms : {60u, 150u, 400u}) {
            Hand hand;
            enter(hand, from);
            const Phase down = hand.phase() == Listening ? Off : Listening;
            hand.touch(300);
            for (int i = 0; i < 3; ++i) {
                hand.move(i ? 2 * Travel : Travel, ms);
                hand.run(StepMs);
                CHECK(hand.phase() == Talking);
                hand.move(-2 * Travel, ms);
                hand.run(StepMs);
                CHECK(hand.phase() == down);
            }
        }
    }
}

void back_to_listening_without_a_gap()
{
    Hand hand;
    enter(hand, From::Listening);
    const uint32_t before = hand.opened_ms;
    const uint32_t from   = hand.raw.now;
    hand.touch();
    for (int i = 0; i < 5; ++i) {
        hand.move(Travel, 150);
        CHECK(hand.phase() == Talking);
        hand.move(-Travel, 150);
        CHECK(hand.phase() == Listening);
    }
    CHECK(hand.aligns == 1);
    if (OpensAtOnce) CHECK(hand.opened_ms - before == hand.raw.now - from);
}

void trembling_at_the_edges_switches_once()
{
    for (const int side : {1, -1}) {
        Hand hand;
        hand.touch();
        hand.move(side * (Travel + 1), 150);
        for (int i = 0; i < 30; ++i) {
            hand.move(-side * 8, 20);
            hand.move(side * 8, 20);
        }
        CHECK(hand.events == 1);
        hand.move(-side * (Back + 1), 60);
        for (int i = 0; i < 30; ++i) {
            hand.move(side * 8, 20);
            hand.move(-side * 8, 20);
        }
        CHECK(hand.events == 2);
    }
}

void nothing_to_take_back()
{
    // No app reads the microphone.
    Hand hand;
    enter(hand, From::NoApp);
    hand.touch();
    for (const int up : {Travel, -Travel, -Travel, Travel}) hand.move(up, 150);
    CHECK(hand.phase() == Off && hand.signals() == 0);

    // It stops while the slider is at the lower end.
    Hand stops;
    stops.touch();
    stops.move(-Travel, 150);
    CHECK(stops.phase() == Listening);
    stops.listening = false;
    stops.run(100);
    stops.listening = true;
    stops.move(Travel, 150);
    CHECK(stops.phase() == Off && stops.starts == 1 && stops.ends == 1);

    // After the limit, sliding back is as good as letting go.
    Hand limit;
    limit.touch();
    limit.move(Travel, 150);
    limit.run(TalkSession::LimitMs + 100);
    CHECK(limit.phase() == LetGo);
    limit.move(-Back, 100);
    CHECK(limit.phase() == Off && limit.ends == 1);
}

/* ---------------------------- A finger that rests ---------------------------- */
void resting_changes_nothing()
{
    for (const From from : {From::Muted, From::Listening}) {
        Hand hand;
        enter(hand, from);
        const Phase phase = hand.phase();
        hand.touch();
        hand.run(TalkSlide::HintMs - 2 * StepMs);
        CHECK(hand.slider().hints());
        hand.run(2 * StepMs);
        CHECK(!hand.slider().hints() && hand.slider().follows());
        // It shifts a little, and loses contact at times. The hints stay away, and the slider stays where it is.
        for (int i = 0; i < 60; ++i) {
            hand.move(i % 2 ? 8 : -8, 300);
            hand.run(600);
            hand.raw.touch = false;
            hand.run(i % 3 * 40);
            hand.raw.touch = true;
            hand.run(100);
            CHECK(!hand.slider().hints() && std::fabs(hand.shown()) < 0.3f);
        }
        CHECK(hand.phase() == phase && hand.signals() == 0 && hand.events == 0);
        // Without lifting it, a slide works.
        hand.move(90, 200);
        CHECK(hand.phase() == Talking && hand.starts == 1);
    }
}

void a_drift_never_adds_up()
{
    // Up to 3 mm per second, both ways.
    for (const uint32_t ms : {60000u, 20000u, 14000u}) {
        for (const int way : {380, -380}) {
            Hand hand;
            hand.touch(way > 0 ? 425 : 40);
            hand.move(way, ms);
            CHECK(hand.events == 0 && hand.phase() == Off);
            hand.run(TalkSlide::StepMs);
            hand.move(way > 0 ? -90 : 90, 200);
            CHECK(hand.phase() == (way > 0 ? Listening : Talking));
        }
    }
}

// Pixels until something happens, for a finger that already moves on the glass.
int way_until_event(Hand& hand, int side, int speed)
{
    const int from   = hand.raw.y;
    const int events = hand.events;
    int way          = 0;
    for (uint32_t ms = StepMs; hand.events == events && way < 200; ms += StepMs) {
        way        = int(ms) * speed / 1000;
        hand.raw.y = from - side * way;
        hand.run(StepMs);
    }
    return way;
}

// However long the finger has rested, and at whatever moment it starts.
void a_slide_counts_every_pixel_after_any_rest()
{
    int longest = 0;
    int longer  = 0;
    int slides  = 0;
    // Exact after a still rest. A finger that has drifted or trembled has no exact start.
    const auto check = [&](Hand& hand, int side, int speed, int wanted, int margin, uint32_t rest) {
        const int way  = way_until_event(hand, side, speed);
        const int tick = speed * int(StepMs) / 1000 + 1;
        ++slides;
        if (way >= wanted - margin && way <= wanted + tick + margin) return;
        if (++longer == 1)
            std::printf("rest %d ms, %d pixels per second: %d instead of %d\n", int(rest), speed, way, wanted);
        longest = std::max(longest, way - wanted);
    };
    for (uint32_t rest = 0; rest <= 2000; rest += StepMs) {
        for (const int speed : {40, 60, 120, 240, 360, 600, 1500}) {
            for (const int side : {1, -1}) {
                Hand still;
                still.touch();
                still.run(rest);
                check(still, side, speed, Travel, 0, rest);
                // The way back begins at the end, or beyond it.
                still.move(side * 12, 40);
                still.run(rest);
                check(still, -side, speed, Back, 0, rest);
                CHECK(still.events == 2);

                if (speed < 120) continue;
                for (const int drift : {12, -12}) {
                    Hand drifts;
                    drifts.touch();
                    drifts.move(drift, 700);
                    drifts.move(drift * int(rest) / 700, rest);
                    CHECK(drifts.events == 0);
                    check(drifts, side, speed, Travel, 8, rest);
                }
            }
        }
    }
    if (longer) std::printf("%d of %d slides are wrong, by up to %d pixels\n", longer, slides, longest);
    CHECK(longer == 0);
}

// Random movements that are too slow or too short, for a long time.
void nothing_starts_by_accident()
{
    uint32_t seed     = 1;
    const auto random = [&seed](int limit) {
        seed = seed * 1664525 + 1013904223;
        return int((seed >> 8) % limit);
    };
    Hand hand;
    hand.touch();
    for (int i = 0; i < 4000; ++i) {
        const int target = Middle - 34 + random(69);
        hand.move(hand.raw.y - target, 40 + random(1500), random(61) - 30 + Middle - hand.raw.x);
        if (random(4) == 0) hand.run(random(2500));
        if (random(6) == 0) {
            hand.raw.touch = false;
            hand.run(random(90));
            hand.raw.touch = true;
        }
    }
    CHECK(hand.events == 0 && hand.signals() == 0);
}

/* ---------------------------------- Hints ---------------------------------- */
void a_touch_only_shows_hints()
{
    Hand hand;
    CHECK(!hand.slider().hints());
    hand.touch();
    CHECK(hand.slider().hints());  // At once.
    hand.run(60);
    hand.lift();
    hand.run(1000);
    CHECK(hand.slider().hints());
    // Another tap starts the time again.
    hand.touch();
    hand.lift();
    hand.run(TalkSlide::HintMs - 4 * StepMs);
    CHECK(hand.slider().hints());
    hand.run(4 * StepMs);
    CHECK(!hand.slider().hints() && hand.signals() == 0 && hand.events == 0);
    // A slide by a finger that has been there for long shows them again.
    hand.touch();
    hand.run(5000);
    CHECK(!hand.slider().hints());
    hand.move(40, 100);
    CHECK(hand.slider().hints());
}

/* ------------------------------- The picture ------------------------------- */
void the_slider_follows_the_finger()
{
    Hand hand;
    hand.touch();
    const int steps[] = {1, 1, 1, 17, 30, 20, -50, -60, -30, 80};
    int way           = 0;
    for (const int step : steps) {
        hand.move(step, 60);
        way += step;
        // One to one from the first pixel, wherever it is.
        CHECK(std::fabs(hand.shown() * TalkSlide::TravelPx - way) < 0.01f);
    }
    hand.lift();
    CHECK(hand.shown() == 0.0f && !hand.slider().follows() && hand.events == 0);
}

void the_slider_follows_after_any_rest()
{
    for (uint32_t rest = 0; rest <= 2000; rest += StepMs) {
        for (const int side : {1, -1}) {
            Hand hand;
            hand.touch();
            hand.run(rest);
            for (int way = 2; way <= Travel; way += 2) {
                hand.move(side * 2, StepMs);
                CHECK(std::fabs(hand.shown() * TalkSlide::TravelPx - side * way) < 0.01f);
            }
        }
    }
}

void the_slider_never_jumps_under_a_finger()
{
    Hand hand;
    hand.touch();
    // Half up, and stays there: the slide has taken too long, so the slider goes back.
    hand.move(45, 150);
    float last = hand.shown();
    for (int i = 0; i < 400; ++i) {
        hand.run(StepMs);
        CHECK(std::fabs(hand.shown() - last) < 0.06f && hand.shown() >= 0.0f);
        last = hand.shown();
    }
    CHECK(last < 0.01f && hand.events == 0);
}

/* ------------------------------- The buttons ------------------------------- */
void the_buttons_work_with_a_finger_on_the_screen()
{
    for (auto button : {&TalkControls::Raw::yellow, &TalkControls::Raw::blue}) {
        Hand hand;
        hand.touch();
        hand.run(3000);
        hand.press(button, 100);
        hand.run(300);
        CHECK(hand.phase() == Listening && hand.starts == 1);
        // The finger has never left, and has not switched anything yet.
        hand.move(-90, 200);
        CHECK(hand.phase() == Off && hand.starts == 1);
        hand.lift();
        hand.run(300);

        hand.forget();
        hand.touch();
        hand.press(button, 1000);
        CHECK(hand.phase() == Talking);
        hand.lift();
        hand.run(1000);
        CHECK(hand.phase() == Off && hand.starts == 1 && hand.ends == 1);
    }
}

void a_button_ends_a_slide_that_has_not_arrived()
{
    for (const uint32_t held : {100u, 1000u}) {
        Hand hand;
        hand.touch();
        hand.move(60, 100);
        CHECK(hand.shown() > 0.6f);
        hand.raw.yellow = true;
        hand.run(StepMs);
        CHECK(!hand.slider().follows());
        // The finger goes on to the end, but the button counts.
        hand.move(60, 100);
        hand.run(held - 100);
        hand.raw.yellow = false;
        hand.run(20);
        CHECK(hand.starts == 1 && hand.phase() == (held > HoldMs ? Phase::Tail : Listening));
        hand.run(1000);
        CHECK(hand.starts == 1);
    }
}

void a_button_does_nothing_while_a_slide_holds()
{
    for (auto button : {&TalkControls::Raw::yellow, &TalkControls::Raw::blue}) {
        for (const uint32_t held : {50u, 100u, 1000u}) {
            Hand hand;
            hand.touch();
            hand.move(90, 200);
            hand.run(500);
            hand.press(button, held);
            hand.run(500);
            CHECK(hand.phase() == Talking && hand.events == 1);
            // Pressed before the finger leaves, and released later: it must be pressed again.
            hand.raw.*button = true;
            hand.run(held);
            hand.lift();
            hand.run(1500);
            CHECK(hand.phase() == Off && hand.starts == 1 && hand.ends == 1);
            hand.raw.*button = false;
            hand.run(500);
            CHECK(hand.phase() == Off && hand.starts == 1);
            hand.press(button, 100);
            hand.run(100);
            CHECK(hand.phase() == Listening);
        }
    }
}

void both_buttons_leave_during_a_slide()
{
    for (const bool arrived : {false, true}) {
        Hand hand;
        hand.touch();
        hand.move(arrived ? 90 : 50, 150);
        hand.raw.yellow = hand.raw.blue = true;
        hand.run(30);
        CHECK(hand.phase() == Off && !hand.open && hand.leaves == 0);
        hand.run(TalkInput::LeaveMs);
        CHECK(hand.leaves == 1);
        // Nothing starts again until the finger has left.
        hand.raw.yellow = hand.raw.blue = false;
        hand.run(300);
        const int starts = hand.starts;
        if (arrived) {
            hand.move(-90, 150);
            hand.move(90, 150);
        }
        CHECK(hand.starts == starts);
    }
}

/* ---------------------------------- Rest ---------------------------------- */
void a_finger_still_down_from_the_launcher_starts_nothing()
{
    Hand hand(false);
    hand.touch();
    hand.move(90, 200);
    hand.move(-180, 200);
    CHECK(hand.events == 0 && !hand.slider().hints() && !hand.slider().follows());
    hand.lift();
    hand.run(ReleaseMs);
    hand.touch();
    hand.move(-90, 200);
    CHECK(hand.phase() == Listening);
}

void losing_permission_needs_a_new_touch()
{
    Hand hand;
    hand.touch();
    hand.move(90, 200);
    hand.allowed = false;
    hand.run(StepMs);
    CHECK(hand.phase() == Off && !hand.open && !hand.slider().holding());
    hand.allowed = true;
    hand.move(-180, 200);
    CHECK(hand.phase() == Off && hand.starts == 1);
    hand.lift();
    hand.run(ReleaseMs);
    hand.touch();
    hand.move(90, 200);
    CHECK(hand.phase() == Talking);
}

void a_stream_that_opens_late_starts_a_held_slide()
{
    Hand hand;
    hand.listening = false;
    hand.touch();
    hand.move(90, 200);
    hand.run(1000);
    CHECK(hand.session.blocked() && hand.starts == 0);
    hand.listening = true;
    hand.run(300);
    CHECK(hand.phase() == Talking && hand.open && hand.starts == 1);
    hand.lift();
    hand.run(500);
    CHECK(hand.phase() == Off && hand.ends == 1);
}

void a_hand_on_the_rim_is_no_touch()
{
    CHECK(TalkSlide::isOnGlass(233, 233) && TalkSlide::isOnGlass(233, 10) && TalkSlide::isOnGlass(456, 233));
    CHECK(TalkSlide::isOnGlass(80, 80) && TalkSlide::isOnGlass(385, 385));
    // This one ended a recording on the watch.
    CHECK(!TalkSlide::isOnGlass(15, 5));
    CHECK(!TalkSlide::isOnGlass(0, 233) && !TalkSlide::isOnGlass(465, 465) && !TalkSlide::isOnGlass(60, 60));
    Hand hand;
    hand.raw.x = 15;
    for (int i = 0; i < 5; ++i) {
        hand.raw.touch = true;
        hand.raw.y     = i % 2 ? 5 : 460;
        hand.run(200);
    }
    CHECK(hand.events == 0 && !hand.slider().hints());
}

}  // namespace

int main()
{
    every_action_in_every_state();
    it_starts_at_the_end_and_stops_with_the_finger();
    the_sound_goes_on_from_listening();
    it_ends_after_three_minutes();
    every_switch_can_be_taken_back();
    one_slide_goes_from_end_to_end();
    back_to_listening_without_a_gap();
    trembling_at_the_edges_switches_once();
    nothing_to_take_back();
    a_lost_contact_is_no_release();
    resting_changes_nothing();
    a_drift_never_adds_up();
    a_slide_counts_every_pixel_after_any_rest();
    nothing_starts_by_accident();
    a_touch_only_shows_hints();
    the_slider_follows_the_finger();
    the_slider_follows_after_any_rest();
    the_slider_never_jumps_under_a_finger();
    the_buttons_work_with_a_finger_on_the_screen();
    a_button_ends_a_slide_that_has_not_arrived();
    a_button_does_nothing_while_a_slide_holds();
    both_buttons_leave_during_a_slide();
    a_finger_still_down_from_the_launcher_starts_nothing();
    losing_permission_needs_a_new_touch();
    a_stream_that_opens_late_starts_a_held_slide();
    a_hand_on_the_rim_is_no_touch();
    std::puts("ok");
}
