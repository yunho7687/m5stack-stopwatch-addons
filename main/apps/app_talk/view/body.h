/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "slide_motion.h"
#include "state.h"
#include "spring.h"
#include "theme.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace talk {

/**
 * @brief Place and shape of the figure, that is the icon with its rings.
 */
struct Pose {
    float lift   = 0.0f;  // Where the slider is: exactly where the finger has it. 1 is the upper end, -1 the lower one.
    float width  = 1.0f;  // Scale of the figure.
    float height = 1.0f;
};

/**
 * @brief Makes the figure a living thing: it breathes, swells with the voice, and is squashed when the slider arrives
 * or is let go. All of this changes its size and shape only, never its place, so it cannot lag behind the finger.
 */
class Body {
public:
    const Pose& pose() const
    {
        return _pose;
    }

    void update(const State& state, uint32_t dtMs)
    {
        const float seconds = dtMs / 1000.0f;
        _slide.update(state, dtMs);

        const bool talking = state.mode == Mode::Talking;

        kick(state);
        const Breath breath = breath_of(state.mode);
        const float ease    = 1.0f - std::exp(-float(dtMs) / 300.0f);
        _depth += (breath.depth - _depth) * ease;
        _pace += (breath.pace - _pace) * ease;
        _phase += _pace * seconds;
        _phase -= std::floor(_phase);

        // Quick to swell, with a little bounce, and slow to sink.
        const bool hears = talking || state.mode == Mode::HandsFree || state.mode == Mode::Muted;
        const float to   = hears && !state.leaving ? state.level : 0.0f;
        _level += (to - _level) * (1.0f - std::exp(-float(dtMs) / (to > _level ? LevelRiseMs : LevelFallMs)));
        // At an end there is less room around the icon.
        _swell.SetTarget(SwellSize * _level * (1.0f - 0.45f * std::min(std::fabs(_slide.value()), 1.0f)));
        _swell.Step(dtMs, _swell.target > _swell.value ? RiseSpring : FallSpring);
        _squash.Step(dtMs, SquashSpring);

        const float size =
            1.0f + _depth * std::sin(_phase * 2.0f * std::numbers::pi_v<float>) + std::max(_swell.value, -0.1f);
        const float squash = std::clamp(_squash.value, -MaxSquash, MaxSquash);
        _pose              = {_slide.value(), size * (1.0f - 0.8f * squash), size * (1.0f + squash)};
    }

private:
    struct Breath {
        float depth;  // Part of the size.
        float pace;   // Breaths per second.
    };
    static constexpr Breath breath_of(Mode mode)
    {
        switch (mode) {
            case Mode::Muted:
                return {0.040f, 0.28f};
            case Mode::HandsFree:
                return {0.050f, 0.36f};
            case Mode::Talking:
                return {0.030f, 0.60f};
            default:
                return {0.022f, 0.22f};
        }
    }

    // Under a finger the figure is flat for a moment when it hits an end, and springs up when it is let go.
    void kick(const State& state)
    {
        const bool at_end = std::fabs(_slide.value()) > 0.97f;
        if (state.leaving) return;
        float speed = 0.0f;
        if (at_end && !_at_end) speed = -SquashSpeed;
        if (_follows && !state.slide.follows) speed = SquashSpeed;
        if (state.mode != _mode && speed == 0.0f) {
            const bool open = state.mode == Mode::Talking || state.mode == Mode::HandsFree;
            speed           = open ? -SquashSpeed : 0.6f * SquashSpeed;
        }
        if (state.blocked && !_blocked) speed = -SquashSpeed;
        if (speed != 0.0f) {
            _squash.velocity = speed;
            _squash.active   = true;
        }
        _at_end  = at_end;
        _follows = state.slide.follows;
        _mode    = state.mode;
        _blocked = state.blocked;
    }

    static constexpr theme::SpringConfig RiseSpring{.stiffness = 520.0f, .damping = 25.0f, .rest_epsilon = 0.0005f};
    static constexpr theme::SpringConfig FallSpring{.stiffness = 130.0f, .damping = 19.0f, .rest_epsilon = 0.0005f};
    static constexpr theme::SpringConfig SquashSpring{.stiffness = 480.0f, .damping = 16.0f, .rest_epsilon = 0.0005f};
    static constexpr float SwellSize   = 0.15f;  // How much a loud voice adds to the size.
    static constexpr float LevelRiseMs = 45.0f;
    static constexpr float LevelFallMs = 200.0f;
    static constexpr float SquashSpeed = 3.4f;  // Gives about 9 %.
    static constexpr float MaxSquash   = 0.14f;

    SlideMotion _slide;
    Spring _swell;
    Spring _squash;
    float _level  = 0.0f;
    float _depth  = 0.0f;
    float _pace   = 0.28f;
    float _phase  = 0.0f;
    bool _at_end  = false;
    bool _follows = false;
    bool _blocked = false;
    Mode _mode    = Mode::Starting;
    Pose _pose;
};

}  // namespace talk
