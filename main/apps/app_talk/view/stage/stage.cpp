/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "stage.h"

namespace talk {

namespace {

constexpr float ClosedScale = 0.94f;
constexpr float ClosedDrop  = 10.0f;  // Pixels below its place. The text cannot scale, so it needs this to move.
constexpr float Black       = 0.01f;  // At this opacity every colour of the theme is black on the panel.
constexpr float Open        = 0.9f;
constexpr uint32_t CalmMs   = 1000;

// A few soft swings of up to 5 pixels, gone after about half a second.
constexpr theme::SpringConfig ShakeSpring{.stiffness = 1200.0f, .damping = 15.0f, .rest_epsilon = 0.1f};
constexpr float ShakeKick = 270.0f;  // Pixels per second.

}  // namespace

void Stage::animateTo(const State& state)
{
    if (state.mode != _mode) _shake_due = state.mode == Mode::Failed;
    _mode    = state.mode;
    _leaving = state.leaving;
    _presence.SetTarget(_leaving ? 0.0f : 1.0f);
}

void Stage::update(const State& state, uint32_t dtMs)
{
    // With the panel off nobody sees the picture leave.
    if (_leaving && _brightness.value() == 0) _presence.SnapTo(0.0f);
    _presence.Step(dtMs, _leaving ? theme::PressSpring : theme::StateSpring);
    if (_leaving && _presence.value < Black) _presence.SnapTo(0.0f);

    _shake.Step(dtMs, ShakeSpring);
    // The microphone usually fails before the first frame, so the shake waits until the picture can be seen.
    if (_shake_due && !_leaving && !_shake.active && _presence.value > Open) {
        _shake_due      = false;
        _shake.velocity = ShakeKick;
        _shake.active   = true;
    }

    _brightness.update(state, dtMs);

    const bool talking = _mode == Mode::Talking || _mode == Mode::Tail;
    const bool moving  = _presence.active || _shake.active;
    // The calm keeps a step away from the answer to a press.
    if (!talking && !moving && !_leaving && state.idleMs >= CalmMs && _brightness.value() > 0) _drift.update(dtMs);
}

void Stage::draw(mcui::render::Canvas&, const Frame&)
{
}

Frame Stage::frame() const
{
    // The opening spring swings past 1 by a hair.
    const float presence = _presence.value < 1.0f ? _presence.value : 1.0f;
    return {.opacity = presence,
            .scale   = ClosedScale + (1.0f - ClosedScale) * presence,
            .dx      = _drift.offset().x + _shake.value,
            .dy      = _drift.offset().y + ClosedDrop * (1.0f - presence),
            .edgeDy  = float(_drift.offset().y),
            .pose    = {}};
}

int Stage::brightness() const
{
    return _brightness.value();
}

bool Stage::closed() const
{
    return _leaving && _presence.value == 0.0f;
}

}  // namespace talk
