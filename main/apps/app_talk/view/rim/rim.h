/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../state.h"
#include "../theme.h"
#include <mooncake_ui/render/surface.h>
#include <array>
#include <cstdint>
#include <vector>

namespace talk {

/**
 * @brief How the light along the edge looks in one state. Every field eases on its own.
 */
struct RimLook {
    float red = 0, green = 0, blue = 0;                 // Main colour, 0..1.
    float crestRed = 0, crestGreen = 0, crestBlue = 0;  // On top of the waves.
    float light      = 0;                               // 0..1
    float depth      = 0;                               // From the edge inwards, in pixels.
    float wave       = 0;                               // Height of the waves that run along it, in pixels.
    float voiceLight = 0;                               // What a loud voice adds.
    float voiceDepth = 0;
    float breath     = 0;  // Part of the light that comes and goes.
};

/**
 * @brief The ring of light around the whole screen. It shines only while the computer gets sound: blue while listening,
 * red-orange while talking. All of it grows out of the edge together, and sinks back into it.
 *
 * It covers too many pixels for drawing commands, so it is drawn straight into the strips, below everything else.
 * While it is dark it costs nothing.
 */
class Rim {
public:
    static constexpr int MaxDepth = 22;  // Above 22, the table no longer gets fast memory.

    Rim();
    void update(const State& state, bool slides, float opacity, uint32_t dtMs);
    void draw(const mcui::render::Surface& target, mcui::render::Point origin, const mcui::render::Rect& area) const;

    // The screen in rows of this height. They are lit anew in turns, so that no frame has to paint the whole ring.
    static constexpr int Band = 16;
    // How deep a row looks different from the last frame, in pixels from the edge. 0: not at all.
    int changedDepth(int band) const
    {
        return _parts[band % Parts].changed;
    }

private:
    static constexpr int Parts   = 4;
    static constexpr int Half    = theme::ScreenSize / 2;
    static constexpr int Quarter = 64;
    static constexpr int Angles  = 4 * Quarter;  // Clockwise from the top.

    struct Pixel {
        uint8_t depth;  // Distance from the edge in 1/8 pixels.
        uint8_t angle;  // In the quarter.
    };
    struct Row {
        uint16_t first;  // In _pixels.
        uint8_t left;
        uint8_t count;
    };
    struct Angle {
        uint32_t redBlue;  // Red in the upper half, blue in the lower one.
        uint16_t steepness;
        uint16_t green;
    };
    // What every fourth row shows.
    struct Part {
        std::array<Angle, Angles> angles{};
        int depth   = 0;  // In pixels.
        int changed = 0;
    };
    void light(Part& part, float opacity) const;
    template <bool Swapped>
    void drawRows(const mcui::render::Surface& target, mcui::render::Point origin,
                  const mcui::render::Rect& area) const;

    std::array<Row, Half> _rows;
    std::vector<Pixel> _pixels;  // One quarter of the screen. The others are its mirror images.
    std::array<uint8_t, 256> _falloff;
    std::array<float, 256> _sine;
    std::array<Part, Parts> _parts;

    RimLook _look;
    float _level   = 0.0f;
    float _wave_a  = 0.0f;  // Phases in turns.
    float _wave_b  = 0.0f;
    float _breath  = 0.0f;
    float _opacity = 0.0f;
    int _next      = 0;  // The part to light first.
};

}  // namespace talk
