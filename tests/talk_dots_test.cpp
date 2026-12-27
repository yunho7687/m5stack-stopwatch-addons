/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// No two dots of the figure may touch, wherever the slider is and however loud the voice. Runs on the computer:
//   c++ -std=c++20 -O2 -Wall -Wextra -Icomponents/mooncake-ui/include -Imain/apps/app_talk \
//       tests/talk_dots_test.cpp main/apps/app_talk/view/visual/*.cpp main/apps/app_talk/view/stage/*.cpp \
//       components/mooncake-ui/src/core/animator.cc \
//       components/mooncake-ui/src/render/{canvas,display_list,frame_arena,font}.cc \
//       -o /tmp/talk_dots_test && /tmp/talk_dots_test
#include <view/body.h>
#include <view/visual/visual.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace mcui::render;
using talk::Mode;

namespace {

struct Dot {
    float x, y, radius;
};

float nearest = 1e9f;
float at_lift = 0.0f;
Mode at_mode  = Mode::Muted;
int frames    = 0;

// Centre and size from the drawn pixels, as the eye sees them.
Dot measure(const DrawCmd& command)
{
    const auto& mask = command.payload.alpha_mask;
    float sum = 0.0f, x_sum = 0.0f, y_sum = 0.0f;
    for (int y = 0; y < mask.src_h; ++y) {
        for (int x = 0; x < mask.src_w; ++x) {
            const float alpha = mask.mask_data[y * mask.src_stride_bytes + x] / 255.0f;
            sum += alpha;
            x_sum += alpha * (x + 0.5f);
            y_sum += alpha * (y + 0.5f);
        }
    }
    return {mask.dst.x + x_sum / sum, mask.dst.y + y_sum / sum, std::sqrt(sum / 3.14159265f)};
}

void check(const DisplayList& list, Mode mode, float lift)
{
    std::vector<Dot> dots;
    for (std::size_t i = 0; i < list.Count(); ++i) {
        const auto& color = list.Data()[i].color;
        if (std::max({color.r, color.g, color.b}) > 0) dots.push_back(measure(list.Data()[i]));
    }
    for (std::size_t i = 0; i < dots.size(); ++i) {
        for (std::size_t j = i + 1; j < dots.size(); ++j) {
            const float free =
                std::hypot(dots[i].x - dots[j].x, dots[i].y - dots[j].y) - dots[i].radius - dots[j].radius;
            if (free >= nearest) continue;
            nearest = free;
            at_lift = lift;
            at_mode = mode;
        }
    }
    ++frames;
}

}  // namespace

int main()
{
    talk::DotSprites sprites;
    talk::Visual visual(sprites);
    talk::Body body;
    std::vector<DrawCmd> storage(talk::theme::VisualCommands);
    talk::State state{.mode = Mode::Muted, .connected = true, .listening = true};
    visual.animateTo(state);

    constexpr std::array Modes{Mode::Muted, Mode::HandsFree, Mode::Talking,   Mode::Tail,
                               Mode::Muted, Mode::Talking,   Mode::HandsFree, Mode::LetGo};
    for (int frame = 0; frame < 60 * 160; ++frame) {
        const float seconds = frame / 60.0f;
        const Mode mode     = Modes[int(seconds / 2.3f) % Modes.size()];
        if (mode != state.mode) {
            state.mode = mode;
            visual.animateTo(state);
        }
        // The finger goes from end to end at many speeds, rests there, and lets go now and then.
        state.slide.follows = std::fmod(seconds, 7.0f) < 5.0f;
        state.slide.hints   = std::fmod(seconds, 5.0f) < 3.0f;
        state.slide.lift =
            std::clamp(1.6f * std::sin(seconds * (1.0f + 3.0f * std::fmod(seconds / 40.0f, 1.0f))), -1.0f, 1.0f);
        state.pressing = std::fmod(seconds, 3.1f) > 2.9f;
        state.level    = std::fmod(seconds, 4.0f) < 2.0f ? 1.0f : std::fabs(std::sin(seconds * 9.0f));
        state.now      = frame * 1000 / 60;
        visual.update(state, 17);
        body.update(state, 17);
        DisplayList list(storage.data(), storage.size());
        Canvas canvas(list, {0, 0, talk::theme::ScreenSize, talk::theme::ScreenSize});
        visual.draw(canvas, {.pose = body.pose()});
        check(list, state.mode, body.pose().lift);
    }
    std::printf("%d frames, the nearest two dots are %.2f pixels apart (mode %d, lift %.2f)\n", frames, nearest,
                int(at_mode), at_lift);
    if (nearest < 0.5f) {
        std::puts("FAILED");
        return 1;
    }
    std::puts("talk_dots: all tests passed");
}
