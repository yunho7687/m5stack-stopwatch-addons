/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/render/canvas.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace talk {

/**
 * @brief Smooth-edged dots at quarter-pixel positions and half-pixel sizes, drawn once and then only copied.
 *
 * RoundRect only knows whole pixels, so slowly moving dots would visibly step. The sprites do not, at a similar cost.
 */
class DotSprites {
public:
    static constexpr float MinDiameter = 2.0f;
    static constexpr float MaxDiameter = 14.0f;

    DotSprites();
    // The background must be black: a dot between two sizes is drawn a little larger and darker.
    void draw(mcui::render::Canvas& canvas, uint32_t id, float x, float y, float diameter,
              mcui::render::Color color) const;

private:
    static constexpr int StepsPerPixel = 2;
    static constexpr int PhaseBits     = 2;
    static constexpr int Phases        = 1 << PhaseBits;
    static constexpr int Sizes         = int((MaxDiameter - MinDiameter) * StepsPerPixel) + 1;

    struct Size {
        std::size_t offset;
        int16_t side;
    };
    std::array<Size, Sizes> _sizes;
    std::vector<uint8_t> _alpha;
};

}  // namespace talk
