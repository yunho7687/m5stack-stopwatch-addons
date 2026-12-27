/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../component.h"
#include "../press_gather.h"
#include "../spring.h"
#include "../theme.h"
#include "dot_sprites.h"
#include "spring_bank.h"
#include <array>

namespace talk {

/**
 * @brief How the figure looks in one state. Every field eases on its own, so any two looks can be mixed.
 */
struct Look {
    float red = 0, green = 0, blue = 0;                    // Main colour, 0..1.
    float accentRed = 0, accentGreen = 0, accentBlue = 0;  // Loud dots while talking, old sound while hands-free.
    float vivid  = 0;  // Lowest saturation, also in the middle of a change of colour.
    float glow   = 0;  // Brightness of all dots.
    float size   = 0;  // Dot diameter, as a part of the room each dot has.
    float spread = 0;  // 0: all rings lie on the innermost one.
    float breath = 0;  // Waves that run outwards from ring to ring.
    float swirl  = 0;  // Two soft arms that turn.
    float trail  = 0;  // Two bright heads that circle and pull a tail behind.
    float spin   = 0;  // Speed of the arms and of the rings, turns per second.
    float flow   = 0;  // Speed of the breath, waves per second.
    float out    = 0;  // The voice bursts outwards.
    float around = 0;  // The voice is written along the tails.
};

/**
 * @brief The living picture around the microphone icon: four rings of dots, calm when idle, driven by the voice while
 * the microphone is open.
 */
class Visual : public Component {
public:
    explicit Visual(const DotSprites& dots);
    void animateTo(const State& state) override;
    void update(const State& state, uint32_t dtMs) override;
    void draw(mcui::render::Canvas& canvas, const Frame& frame) override;

private:
    static constexpr int Rings = 4;
    static constexpr std::array<int, Rings> Slots{28, 32, 36, 40};  // Dots in each ring.
    static constexpr int Dots = Slots[0] + Slots[1] + Slots[2] + Slots[3];
    static_assert(Dots <= int(theme::VisualCommands));
    static constexpr int LookFields = sizeof(Look) / sizeof(float);
    static constexpr int RingFields = LookFields + 2;
    static constexpr int SineSteps  = 256;
    static constexpr int TrackSteps = 128;

    // What one ring shows. Each ring follows the next inner one, so every change floods outwards from the icon.
    struct Ring {
        Look look;
        float kick   = 0.0f;
        float gather = 0.0f;
    };

    // Fast, in 256 steps. Good for light and size, too coarse for the angle of a whole ring.
    float sine(float turns) const
    {
        return _sine[int(turns * SineSteps) & (SineSteps - 1)];
    }
    void record(float level, uint32_t dtMs);
    float levelBefore(float ms) const;

    const DotSprites& _dots;
    std::array<float, SineSteps> _sine;
    std::array<mcui::render::PointF, Dots> _places;  // Of each dot in its ring, before the ring turns.

    SpringBank<LookFields> _springs;
    const mcui::core::SpringConfig* _motion = &theme::StateSpring;
    Mode _mode                              = Mode::Starting;
    bool _blocked                           = false;
    Spring _kick;  // The knock of the button: rests at 0.
    PressGather _gather{0.5f};
    std::array<Ring, Rings> _rings;

    // The voice level of the last seconds, newest first from _track_head.
    std::array<float, TrackSteps> _track{};
    int _track_head      = 0;
    uint32_t _since_step = 0;
    float _level         = 0.0f;

    // Phases in turns, 0..1.
    float _spin  = 0.0f;
    float _swirl = 0.0f;
    float _lean  = 0.0f;
    float _flow  = 0.0f;
    float _orbit = 0.0f;
    float _petal = 0.0f;
};

}  // namespace talk
