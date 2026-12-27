/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "state.h"
#include "spring.h"
#include "theme.h"
#include <algorithm>
#include <cmath>

namespace talk {

/**
 * @brief Where the slider is: 0 in the middle, 1 at the upper end, -1 at the lower one.
 *
 * It is exactly where the finger has it, in every mode. Otherwise it goes to its place by itself: up while push-to-talk
 * is held, else to the middle. Whenever that changes, it goes on from its place and speed.
 */
class SlideMotion {
public:
    float value() const
    {
        return _target + _rest.value;
    }

    void update(const State& state, uint32_t dtMs)
    {
        const bool slides = state.mode == Mode::Muted || state.mode == Mode::HandsFree || state.mode == Mode::Tail ||
                            state.mode == Mode::Talking || state.mode == Mode::LetGo;
        const bool follows = state.slide.follows && slides && !state.leaving;
        const float target = follows ? state.slide.lift : state.mode == Mode::Talking ? 1.0f : 0.0f;
        const float moved  = target - _target;
        if (follows != _follows || (!follows && moved != 0.0f)) {
            // The finger lets go of it or takes it. Its place stays, and what is left of the way eases away.
            _rest.value -= moved;
            if (_follows) _rest.velocity += _speed;
            _rest.active = true;
            _spring      = follows || std::fabs(_rest.value) < NearEnd ? &theme::PressSpring : &theme::StateSpring;
            _speed       = 0.0f;
        } else if (dtMs > 0) {
            _speed += (moved * 1000.0f / dtMs - _speed) * SpeedPart;
        }
        _follows = follows;
        _target  = target;
        _rest.Step(dtMs, *_spring);

        // The ends are solid, apart from a little spring.
        const float limited = std::clamp(value(), -1.0f - Give, 1.0f + Give);
        if (limited == value()) return;
        _rest.value    = limited - _target;
        _rest.velocity = 0.0f;
    }

private:
    static constexpr float NearEnd   = 0.2f;
    static constexpr float Give      = 0.05f;
    static constexpr float SpeedPart = 0.5f;  // Smooths the speed of the finger, which comes in steps.

    float _target = 0.0f;
    float _speed  = 0.0f;  // Of the finger, per second.
    bool _follows = false;
    Spring _rest;  // From the target to where it is.
    const mcui::core::SpringConfig* _spring = &theme::StateSpring;
};

}  // namespace talk
