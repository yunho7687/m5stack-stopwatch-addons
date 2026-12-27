/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../component.h"
#include "../spring.h"
#include "../theme.h"
#include "drift.h"
#include "panel_brightness.h"

namespace talk {

/**
 * @brief Opening, leaving and error motion of the whole picture, its slow drift, and the panel brightness.
 */
class Stage : public Component {
public:
    void animateTo(const State& state) override;
    void update(const State& state, uint32_t dtMs) override;
    void draw(mcui::render::Canvas& canvas, const Frame& frame) override;

    Frame frame() const;
    int brightness() const;
    bool closed() const;

private:
    Spring _presence;  // 0: not there, 1: fully open.
    Spring _shake;     // Pixels to the right.
    Drift _drift;
    PanelBrightness _brightness;
    Mode _mode      = Mode::Starting;
    bool _leaving   = false;
    bool _shake_due = false;
};

}  // namespace talk
