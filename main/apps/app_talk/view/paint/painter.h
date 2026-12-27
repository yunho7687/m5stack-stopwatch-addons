/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../mask_rasterizer.h"
#include "../rim/rim.h"
#include "../theme.h"
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/display_backend.h>
#include <mooncake_ui/render/display_list.h>
#include <array>
#include <cstdint>

namespace talk {

/**
 * @brief Paints what changed since the last frame, in small cells from the top to the bottom.
 *
 * The compositor of the library joins changes that touch into one box. The ring of light around the screen would make
 * that box the whole screen on every frame. Here only the cells under the ring and under the figure are sent.
 */
class Painter {
public:
    using DisplayList = mcui::render::DisplayList;

    Painter(mcui::render::IDisplayBackend& display, const std::array<mcui::render::Surface, 2>& strips,
            MaskRasterizer& rasterizer);

    // Paint everything next time: something else has drawn on the screen.
    void invalidate()
    {
        _all = true;
    }
    // The commands of both lists must be in the order of their ids.
    mcui::render::FrameStats paint(const DisplayList& before, const DisplayList& now, const Rim& rim);
    // Draws one part of the picture, without looking at what changed.
    static uint32_t drawArea(MaskRasterizer& rasterizer, const DisplayList& list, const Rim* rim,
                             const mcui::render::Surface& target, const mcui::render::Rect& area);

private:
    static constexpr int Cell  = Rim::Band;
    static constexpr int Count = (theme::ScreenSize + Cell - 1) / Cell;  // In each direction.
    static_assert(Count <= 32);
    static constexpr int JoinCells = 3;  // Sending a gap of so many cells is quicker than starting again behind it.

    void mark(const mcui::render::DrawCmd& command);
    void sortIntoRows(const DisplayList& list);

    mcui::render::IDisplayBackend& _display;
    const std::array<mcui::render::Surface, 2> _strips;
    MaskRasterizer& _rasterizer;

    struct Row {
        std::array<uint8_t, Count> depth;  // How deep below the edge each cell begins, 255 outside the screen.
        int16_t left;                      // First visible column.
    };
    std::array<Row, Count> _rows;
    std::array<uint32_t, Count> _marked{};  // One bit for each cell.
    // The commands that touch each row of cells, one bit for each, so that a piece need not look at all of them.
    std::array<std::array<uint32_t, (theme::Commands + 31) / 32>, Count> _touching{};
    bool _all    = true;
    bool _second = false;  // The strip to draw into.
};

}  // namespace talk
