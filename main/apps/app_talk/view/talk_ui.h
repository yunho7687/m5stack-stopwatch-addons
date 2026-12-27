/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "body.h"
#include "component.h"
#include "mask_rasterizer.h"
#include "steady_use.h"
#include "theme.h"
#include "hints/hints.h"
#include "paint/painter.h"
#include "rim/rim.h"
#include "stage/stage.h"
#include "status/status.h"
#include "visual/visual.h"
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/display_backend.h>
#include <array>
#include <vector>

namespace talk {

/**
 * @brief Owns the components and paints them as one picture. Every frame reads most of this object, so keep it in fast
 * memory.
 */
class TalkUi {
public:
    // Draws into the strips in turn. The display may still be sending one while the other is drawn.
    TalkUi(mcui::render::IDisplayBackend& display, const std::array<mcui::render::Surface, 2>& strips);

    // Advances to state.now and paints what changed.
    mcui::render::FrameStats update(const State& now);

    // The brightness the panel should have now, 0..100.
    int brightness() const
    {
        return _stage.brightness();
    }
    // The leaving animation has ended.
    bool closed() const
    {
        return _stage.closed();
    }
    // Something else has drawn on the screen.
    void invalidate()
    {
        _painter.invalidate();
    }
    // Draws the last picture once more from scratch, with or without the light along the edge.
    void redraw(const mcui::render::Surface& target, bool rim);

private:
    static constexpr std::size_t IndexSlots = mcui::render::DisplayList::RecommendedIndexCapacity(theme::Commands);
    using Commands                          = std::array<mcui::render::DrawCmd, theme::Commands>;
    using Index                             = std::array<int32_t, IndexSlots>;

    Stage _stage;
    Body _body;
    SteadyUse _use;
    Rim _rim;
    const DotSprites _dots;
    Visual _visual{_dots};
    Hints _hints;
    Status _status;
    const std::array<Component*, 4> _components{&_stage, &_visual, &_hints, &_status};  // In drawing order.
    State _state;
    bool _started = false;

    const mcui::render::DisplayCaps _caps;
    std::vector<float> _vector_scratch;
    Commands _commands{};
    Commands _previous{};
    Index _index{};
    Index _previous_index{};
    std::array<mcui::render::DisplayList, 2> _lists;  // Of this frame and of the last one, in turns.
    int _current = 0;
    MaskRasterizer _rasterizer;
    Painter _painter;
};

}  // namespace talk
