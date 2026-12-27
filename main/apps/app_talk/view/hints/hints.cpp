/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "hints.h"
#include <algorithm>
#include <cmath>

namespace talk {

namespace {

constexpr float RestLight    = 0.58f;
constexpr float TouchedLight = 0.86f;
constexpr float AwayLight    = 0.30f;  // The other one, while the finger slides.
constexpr float AimMs        = 40.0f;
constexpr float AimFull      = 0.45f;  // Of the way to an end: the choice is clear here.
// Near an end, the figure and the heading need the place of the sentence there. It has been read by then.
constexpr float Goes = 0.50f;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

}  // namespace

void Hints::animateTo(const State& state)
{
    // Leaving mutes the microphone. The picture fades as it is, without announcing that.
    _leaves = state.leaving;
    if (_leaves) return;
    if (state.mode != _mode) _armed = false;
    _mode = state.mode;

    static constexpr Hint Talk{talk_hint::SlideUpToTalk, theme::Talk};
    static constexpr Hint Listen{talk_hint::SlideDownToListen, theme::HandsFree};
    static constexpr Hint Mute{talk_hint::SlideDownToMute, theme::Muted};
    static constexpr Hint Release{talk_hint::ReleaseToMute, theme::Muted};
    // Without an app that reads the microphone, sliding starts nothing.
    const bool muted     = state.mode == Mode::Muted && !state.blocked && state.listening;
    const bool listening = state.mode == Mode::HandsFree && state.listening;
    _above.show(muted || listening ? Talk : Hint{});
    _below.show(muted ? Listen : listening ? Mute : state.mode == Mode::Talking ? Release : Hint{});
}

void Hints::update(const State& state, uint32_t dtMs)
{
    if (_leaves) return;
    _above.update(dtMs, theme::StateSpring);
    _below.update(dtMs, theme::StateSpring);
    _touch.SetTarget(state.slide.hints || state.mode == Mode::Talking ? 1.0f : 0.0f);
    _touch.Step(dtMs, theme::StateSpring);

    const bool slides = state.slide.follows && state.mode != Mode::Talking;
    if (!slides || std::fabs(state.slide.lift) < 0.5f) _armed = true;
    const float aim = slides && _armed ? std::clamp(state.slide.lift / AimFull, -1.0f, 1.0f) : 0.0f;
    _aim += (aim - _aim) * (1.0f - std::exp(-float(dtMs) / AimMs));
    if (std::fabs(aim - _aim) < 0.004f) _aim = aim;
}

void Hints::draw(mcui::render::Canvas& canvas, const Frame& frame)
{
    const auto left = [&](float lift) {
        return std::clamp((theme::HintGone - lift) / (theme::HintGone - Goes), 0.0f, 1.0f);
    };
    drawHint(canvas, frame, theme::ids::Hints, _above, _aim, left(frame.pose.lift));
    drawHint(canvas, frame, theme::ids::Hints + theme::HintsCommands / 2, _below, -_aim, left(-frame.pose.lift));
}

void Hints::drawHint(mcui::render::Canvas& canvas, const Frame& frame, uint32_t id, const Swap<Hint>& hint, float aim,
                     float opacity) const
{
    const auto& [words, color] = hint.shown();
    const float rest           = mix(RestLight, TouchedLight, std::clamp(_touch.value, 0.0f, 1.0f));
    const float light          = aim > 0.0f ? mix(rest, 1.0f, aim) : mix(rest, AwayLight, -aim);
    const float seen           = light * opacity * hint.opacity() * frame.opacity;
    if (seen <= 0.004f) return;
    const auto paint = theme::faded(theme::Color::Lerp(theme::Text, color, std::max(aim, 0.0f)), seen);
    const int dx     = std::lround(frame.dx);
    const int dy     = std::lround(frame.edgeDy);
    for (const auto& word : words) {
        canvas.AlphaMask(id++, {int16_t(word.x + dx), int16_t(word.y + dy)}, word.mask, word.width, word.height,
                         word.width, 8, paint);
    }
}

}  // namespace talk
