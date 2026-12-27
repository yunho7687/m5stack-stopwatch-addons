/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "panel_brightness.h"
#include <algorithm>
#include <cmath>

namespace talk {

namespace {

constexpr float WakeMs   = 35.0f;   // Time constant. Four of them, about 150 ms, reach the full brightness.
constexpr float Arrived  = 0.005f;  // About one percent of brightness at the top, far less at the bottom.
constexpr int ReadableAt = 15;      // Percent at which the text can still be read across a desk.
constexpr int NoticedAt  = 30;
constexpr int SavingAt   = 10;  // Percent on battery.

float sight(int percent)
{
    return std::sqrt(percent / 100.0f);
}

}  // namespace

int PanelBrightness::choose(const State& state)
{
    const int full = std::clamp(state.brightness, 0, 100);
    if (state.connected) {
        if (state.idleMs < ConnectedDimMs) return full;
        // An open microphone must still be noticed from the side of the desk, so it gives up less.
        if (state.mode == Mode::HandsFree) return std::max(full * 3 / 5, std::min(full, NoticedAt));
        return std::max(full * 2 / 5, std::min(full, ReadableAt));
    }
    if (state.idleMs < BatteryDimMs) return full;
    if (state.idleMs >= BatteryOffMs) return 0;
    // The lowest setting the owner can choose equals SavingAt, and must still save something.
    return std::min(SavingAt, (full + 1) / 2);
}

void PanelBrightness::update(const State& state, uint32_t dtMs)
{
    const bool started = _target >= 0;
    int target         = choose(state);
    // Lighting up a picture that is fading out would flash. But a panel that is off gets no picture, and the old one
    // would show up when the app has closed, so there must be some light for the last, black picture.
    if (started && state.leaving) target = std::min(std::max(_shown, 1), std::clamp(state.brightness, 0, 100));

    const float goal = sight(target);
    if (target != _target) {
        _target = target;
        _speed  = (_sight - goal) / FadeMs;
    }

    if (!started) {
        _sight = goal;  // The launcher already shows this brightness.
    } else if (_sight > goal) {
        _sight = std::max(goal, _sight - _speed * dtMs);
    } else if (_sight < goal) {
        _sight += (goal - _sight) * (1.0f - std::exp(-float(dtMs) / WakeMs));
        if (goal - _sight < Arrived) _sight = goal;
    }

    // Rounding up gives each of the last percents a time in proportion to how large the step after it looks. It also
    // lights the panel in the first frame of waking up. The margin is for the error of the square root.
    _shown = _sight == goal ? target : int(std::ceil(100.0f * _sight * _sight - 0.01f));
}

}  // namespace talk
