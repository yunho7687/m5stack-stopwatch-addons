/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "talk_ui.h"
#include <algorithm>

using namespace mcui::render;

namespace talk {

TalkUi::TalkUi(IDisplayBackend& display, const std::array<Surface, 2>& strips)
    : _caps(display.Caps()),
      _vector_scratch(_caps.width + 256),
      _lists{DisplayList(_commands.data(), _commands.size(), _index.data(), _index.size()),
             DisplayList(_previous.data(), _previous.size(), _previous_index.data(), _previous_index.size())},
      _painter(display, strips, _rasterizer)
{
    _rasterizer.SetVectorScratch({_vector_scratch.data(), _vector_scratch.size() * sizeof(float)});
}

FrameStats TalkUi::update(const State& now)
{
    State state     = now;
    state.listening = _use.update(now);

    const bool changed = !_started || state.mode != _state.mode || state.leaving != _state.leaving ||
                         state.connected != _state.connected || state.listening != _state.listening ||
                         state.blocked != _state.blocked;
    const uint32_t dt = _started ? std::min(state.now - _state.now, theme::MaxStepMs) : 0;
    _state            = state;
    _started          = true;

    for (auto* component : _components) {
        if (changed) component->animateTo(state);
        component->update(state, dt);
    }
    const float lift = _body.pose().lift;
    _body.update(state, dt);
    Frame frame = _stage.frame();
    frame.pose  = _body.pose();
    _rim.update(state, frame.pose.lift != lift, frame.opacity, dt);

    // Nothing can be seen while the panel is off.
    if (_stage.brightness() == 0) return {.status = RenderStatus::kIdle};

    const DisplayList& before = _lists[_current];
    _current                  = 1 - _current;
    DisplayList& list         = _lists[_current];
    list.Clear();
    Canvas canvas(list, {0, 0, _caps.width, _caps.height});
    for (auto* component : _components) component->draw(canvas, frame);
    return _painter.paint(before, list, _rim);
}

void TalkUi::redraw(const Surface& target, bool rim)
{
    Painter::drawArea(_rasterizer, _lists[_current], rim ? &_rim : nullptr, target, {0, 0, _caps.width, _caps.height});
}

}  // namespace talk
