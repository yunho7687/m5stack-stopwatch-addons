/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "state.h"
#include <apps/app_talk/view/stage/drift.h>
#include <apps/app_talk/view/stage/panel_brightness.h>
#include <apps/app_talk/view/status/swap.h>
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <array>
#include <string_view>

namespace monitor {

/**
 * @brief Two rings, CPU outside and GPU inside, around the temperature of the processor. Without data, a text says what
 * to do. Keeps still while nothing changes; the slow drift and the dimming are those of Talk.
 *
 * Reads State and nothing else, so it also runs in tools/monitor_preview on the computer.
 */
class MonitorUi {
public:
    // Draws into the strips in turn. The display may still be sending one while the other is drawn.
    MonitorUi(mcui::render::IDisplayBackend& display, const std::array<mcui::render::Surface, 2>& strips);

    // Advances to state.now and paints what changed.
    mcui::render::FrameStats update(const State& state);

    // The brightness the panel should have now, 0..100.
    int brightness() const
    {
        return _brightness.value();
    }
    // The leaving animation has ended.
    bool closed() const;
    mcui::render::Compositor& compositor()
    {
        return _compositor;
    }

private:
    static constexpr std::size_t CommandCount = 40;
    static constexpr std::size_t IndexSlots   = mcui::render::DisplayList::RecommendedIndexCapacity(CommandCount);
    using Commands                            = std::array<mcui::render::DrawCmd, CommandCount>;
    using Index                               = std::array<int32_t, IndexSlots>;

    struct Ring;
    void drawRing(mcui::render::Canvas& canvas, const Ring& ring, float part) const;
    void drawStats(mcui::render::Canvas& canvas) const;
    void drawMessage(mcui::render::Canvas& canvas, Mode mode) const;

    State _state;
    model::MacStats _stats;  // The last ones that were live, to fade out.
    bool _started = false;
    mcui::core::SpringState _cpu;  // Filled part of the ring, 0..1.
    mcui::core::SpringState _gpu;
    mcui::core::SpringState _presence;  // 0: not there, 1: fully open.
    talk::Swap<Mode> _page;
    talk::Drift _drift;
    talk::PanelBrightness _brightness;
    float _opacity = 0.0f;  // Of the page.
    int _dx        = 0;
    int _dy        = 0;  // Of the rings.
    int _page_dy   = 0;

    const mcui::render::DisplayCaps _caps;
    Commands _commands{};
    Commands _previous{};
    Index _index{};
    Index _previous_index{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace monitor
