/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Runs on the computer:
//   c++ -std=c++20 -O1 -Wall -Wextra -fsanitize=address,undefined -Icomponents/mooncake-ui/include \
//       tests/talk_press_test.cpp components/mooncake-ui/src/core/animator.cc -o /tmp/talk_press_test && \
//       /tmp/talk_press_test
#include "../main/apps/app_talk/view/press_gather.h"
#include "../main/apps/app_talk/view/slide_motion.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using talk::Mode;
using talk::PressGather;
using talk::SlideMotion;
using talk::State;

#define CHECK(condition)                                                         \
    if (!(condition)) {                                                          \
        std::printf("%s: line %d failed: %s\n", __func__, __LINE__, #condition); \
        std::exit(1);                                                            \
    }

using talk::theme::PressMs;

namespace {

constexpr uint32_t FrameMs = 4;  // Finer than the screen, so that a jump cannot hide in a step.

struct Picture {
    PressGather gather;
    State state{.mode = Mode::Muted};
    float speed   = 0.0f;  // Per millisecond.
    float highest = 0.0f;

    explicit Picture(Mode mode, float listening = 0.5f) : gather(listening)
    {
        state.mode = mode;
        run(100);
    }
    void run(uint32_t ms)
    {
        for (uint32_t t = 0; t < ms; t += FrameMs) {
            const float before = gather.value();
            gather.update(state, FrameMs);
            const float now = (gather.value() - before) / FrameMs;
            // The strongest pull is 1.25 * 900 per second squared, so neither place nor speed can jump.
            CHECK(std::fabs(now - speed) < 0.0065f && std::fabs(now) < 0.02f);
            speed   = now;
            highest = std::max(highest, gather.value());
        }
    }
    void press(uint32_t ms)
    {
        state.pressing = true;
        run(ms);
        state.pressing = false;
    }
};

void answers_in_the_first_frame()
{
    for (const Mode mode : {Mode::Muted, Mode::HandsFree, Mode::Tail}) {
        Picture picture(mode);
        CHECK(picture.gather.value() == 0.0f);
        picture.state.pressing = true;
        picture.gather.update(picture.state, 16);
        CHECK(picture.gather.value() > 0.02f);
    }
}

void gathers_until_it_is_decided()
{
    Picture picture(Mode::Muted);
    picture.state.pressing = true;
    float before           = 0.0f;
    for (int t = 0; t < int(PressMs); t += FrameMs) {
        picture.run(FrameMs);
        CHECK(picture.gather.value() > before);
        before = picture.gather.value();
    }
    CHECK(before > 0.85f && before < 1.0f);

    Picture listening(Mode::HandsFree);
    listening.press(PressMs);
    CHECK(listening.gather.value() > 0.42f && listening.gather.value() < 0.5f);
}

void flows_on_whatever_becomes_of_it()
{
    for (const Mode from : {Mode::Muted, Mode::HandsFree}) {
        for (uint32_t ms = FrameMs; ms <= PressMs; ms += FrameMs) {
            // A tap, a hold, a cancelled press, the cable pulled, and leaving.
            for (const Mode to :
                 {from == Mode::Muted ? Mode::HandsFree : Mode::Muted, Mode::Talking, from, Mode::NotConnected}) {
                Picture picture(from);
                picture.press(ms);
                const float decided = picture.gather.value();
                picture.state.mode  = to;
                picture.run(40);
                // A hold goes on gathering.
                CHECK(to != Mode::Talking || !(decided > 0.05f) || picture.gather.value() > decided);
                picture.run(1000);
                CHECK(picture.gather.value() == 0.0f && picture.highest < 1.25f);
            }
            Picture leaving(from);
            leaving.press(ms);
            leaving.state.pressing = true;
            leaving.state.leaving  = true;
            leaving.run(1000);
            CHECK(leaving.gather.value() == 0.0f);
        }
    }
}

void a_quick_tap_can_be_seen()
{
    Picture picture(Mode::Muted);
    picture.press(50);
    picture.state.mode = Mode::HandsFree;
    picture.run(1000);
    CHECK(picture.highest > 0.25f);
}

void nothing_moves_where_a_press_does_nothing()
{
    for (const Mode mode : {Mode::Starting, Mode::Failed, Mode::NotConnected, Mode::Talking, Mode::LetGo}) {
        Picture picture(mode);
        picture.press(PressMs);
        CHECK(picture.highest == 0.0f);
    }
    Picture still(Mode::HandsFree, 0.0f);
    still.press(PressMs);
    CHECK(still.highest == 0.0f);
}

void a_finger_gathers_a_little()
{
    Picture picture(Mode::Muted);
    picture.state.slide = {.hints = true, .follows = true};
    picture.gather.update(picture.state, 16);
    CHECK(picture.gather.value() > 0.02f);
    picture.run(500);
    CHECK(picture.gather.value() > 0.3f && picture.gather.value() < 0.4f);
    // It rests there: the hints go, and the picture with them.
    picture.state.slide.hints = false;
    picture.run(1000);
    CHECK(picture.gather.value() == 0.0f);
}

/* ------------------------------- The slider ------------------------------- */
struct Slider {
    SlideMotion motion;
    State state{.mode = Mode::Muted};
    float last = 0.0f;

    // Plays one step and checks that nothing jumps. "finger" is how far the finger moves in it.
    void step(float finger = 0.0f)
    {
        state.slide.lift   = std::clamp(state.slide.lift + finger, -1.0f, 1.0f);
        const float before = motion.value();
        motion.update(state, FrameMs);
        // The springs alone move it by less than 1.3 % of the way in one millisecond, or as fast as it was already.
        const float moved = std::fabs(motion.value() - before);
        CHECK(moved <= std::fabs(finger) + std::max(0.013f * FrameMs, last));
        last = moved + 0.0001f;
        CHECK(std::fabs(motion.value()) <= 1.051f);
    }
    void run(uint32_t ms)
    {
        for (uint32_t t = 0; t < ms; t += FrameMs) step();
    }
    void slide(float to, uint32_t ms)
    {
        if (!state.slide.follows) state.slide.lift = 0.0f;
        state.slide.follows = true;
        const float each    = (to - state.slide.lift) * FrameMs / ms;
        for (uint32_t t = 0; t < ms; t += FrameMs) step(each);
    }
    void release(Mode mode)
    {
        state.slide.follows = false;
        state.slide.lift    = 0.0f;
        state.mode          = mode;
    }
};

void the_slider_is_where_the_finger_is()
{
    Slider slider;
    slider.run(100);
    slider.slide(0.6f, 100);
    CHECK(std::fabs(slider.motion.value() - 0.6f) < 0.005f);
    slider.slide(-0.9f, 200);
    CHECK(std::fabs(slider.motion.value() + 0.9f) < 0.005f);
}

void the_slider_goes_to_its_place()
{
    for (const Mode from : {Mode::Muted, Mode::HandsFree, Mode::Tail}) {
        for (const float way : {-0.93f, -0.5f, 0.0f, 0.5f, 0.93f}) {
            for (const uint32_t ms : {40u, 100u, 400u}) {
                for (const Mode to : {Mode::Muted, Mode::HandsFree, Mode::Talking, Mode::NotConnected}) {
                    Slider slider;
                    slider.state.mode = from;
                    slider.run(100);
                    slider.slide(way, ms);
                    slider.release(to);
                    slider.run(1200);
                    CHECK(slider.motion.value() == (to == Mode::Talking ? 1.0f : 0.0f));
                    // Held by a button or by the finger, it goes back the same way.
                    slider.release(Mode::Tail);
                    slider.run(1200);
                    CHECK(slider.motion.value() == 0.0f);
                }
            }
        }
    }
}

void the_slider_can_be_taken_on_its_way()
{
    for (uint32_t after = FrameMs; after < 400; after += FrameMs) {
        for (const float again : {-0.93f, 0.93f}) {
            Slider slider;
            slider.run(100);
            slider.slide(0.8f, 120);
            slider.release(Mode::Muted);
            slider.run(after);
            slider.slide(again, 160);
            // What was left of the way back is gone soon.
            slider.run(200);
            CHECK(std::fabs(slider.motion.value() - again) < 0.02f);
        }
    }
}

}  // namespace

int main()
{
    a_finger_gathers_a_little();
    the_slider_is_where_the_finger_is();
    the_slider_goes_to_its_place();
    the_slider_can_be_taken_on_its_way();
    answers_in_the_first_frame();
    gathers_until_it_is_decided();
    flows_on_whatever_becomes_of_it();
    a_quick_tap_can_be_seen();
    nothing_moves_where_a_press_does_nothing();
    std::puts("ok");
}
