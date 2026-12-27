/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "body.h"
#include "state.h"
#include <mooncake_ui/render/canvas.h>

namespace talk {

/**
 * @brief How the whole picture is shown at this moment. Stage decides it; the other components apply it.
 */
struct Frame {
    float opacity = 1.0f;  // Pass every colour through theme::faded().
    float scale   = 1.0f;  // For geometry, about the screen centre. Bitmap text cannot scale and ignores it.
    float dx      = 0.0f;  // Added to every position, in pixels.
    float dy      = 0.0f;
    float edgeDy  = 0.0f;  // Instead of dy for what follows the edge: that does not sink when the picture closes.
    Pose pose;             // Of the figure.
};

/**
 * @brief One part of the Talk screen. The constructor creates it, the destructor frees it.
 *
 * Components read State and Frame and nothing else: no HAL, USB, audio, clock or allocation after construction.
 * They therefore also run in tools/talk_preview on the computer.
 */
class Component {
public:
    virtual ~Component() = default;

    // Mode, leaving, connected, listening or blocked changed. Also called once before the first update. Move targets
    // here; the current values stay as they are, so an animation that is interrupted goes on from where it is.
    virtual void animateTo(const State& state) = 0;
    // Advances the animation. dt is at most theme::MaxStepMs.
    virtual void update(const State& state, uint32_t dtMs) = 0;
    // Adds this frame's drawing commands. Ids start at the component's base in theme::ids and stay the same from
    // frame to frame, so that only what changed is painted.
    virtual void draw(mcui::render::Canvas& canvas, const Frame& frame) = 0;
};

}  // namespace talk
