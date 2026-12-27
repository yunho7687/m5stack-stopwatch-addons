/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "dot_sprites.h"
#include "../theme.h"
#include <algorithm>
#include <cmath>

namespace talk {
namespace {

// Like std::ceil and std::floor of value + 0.5, but without a call. For what lies on the screen or near it.
int above(float value)
{
    const int whole = int(value);
    return whole + (value > float(whole));
}
int nearest(float value)
{
    constexpr int Offset = 1 << 14;
    return int(value + (Offset + 0.5f)) - Offset;
}

}  // namespace

DotSprites::DotSprites()
{
    std::size_t total = 0;
    for (int i = 0; i < Sizes; ++i) {
        // Room for the soft edge and for a shift of almost one pixel.
        const float diameter = MinDiameter + float(i) / StepsPerPixel;
        _sizes[i]            = {total, int16_t(std::ceil(diameter + 1.75f))};
        total += Phases * Phases * _sizes[i].side * _sizes[i].side;
    }
    _alpha.resize(total);

    auto* pixel = _alpha.data();
    for (int i = 0; i < Sizes; ++i) {
        const float radius = (MinDiameter + float(i) / StepsPerPixel) / 2;
        for (int phase = 0; phase < Phases * Phases; ++phase) {
            const float cx = radius + float(phase % Phases) / Phases;
            const float cy = radius + float(phase / Phases) / Phases;
            for (int y = 0; y < _sizes[i].side; ++y) {
                for (int x = 0; x < _sizes[i].side; ++x) {
                    // Near the edge this equals the distance to it, without a square root.
                    const float inside = (radius * radius - (x - cx) * (x - cx) - (y - cy) * (y - cy)) / (2 * radius);
                    *pixel++           = uint8_t(std::clamp(inside + 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                }
            }
        }
    }
}

void DotSprites::draw(mcui::render::Canvas& canvas, uint32_t id, float x, float y, float diameter,
                      mcui::render::Color color) const
{
    diameter          = std::clamp(diameter, 0.0f, MaxDiameter);
    const int index   = diameter > MinDiameter ? above((diameter - MinDiameter) * StepsPerPixel) : 0;
    const auto& size  = _sizes[index];
    const float drawn = MinDiameter + float(index) / StepsPerPixel;
    // Take the light that the larger sprite adds out of the colour. A whole ring can then grow without steps.
    const float light = diameter * diameter / (drawn * drawn);
    // The sprite starts half a pixel outside the dot. Count in phases, rounded to the nearest one.
    const float edge = drawn / 2 + 0.5f;
    const int left   = nearest((x - edge) * Phases);
    const int top    = nearest((y - edge) * Phases);
    const int phase  = (top & (Phases - 1)) * Phases + (left & (Phases - 1));
    canvas.AlphaMask(id, {int16_t(left >> PhaseBits), int16_t(top >> PhaseBits)},
                     _alpha.data() + size.offset + phase * size.side * size.side, size.side, size.side, size.side, 8,
                     theme::faded(color, light));
}

}  // namespace talk
