/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "drift.h"
#include <algorithm>

namespace talk {

namespace {

// The legs of the spiral go right, down, left, up and are 1, 1, 2, 2, 3, 3... pixels long.
Drift::Offset spiral(int steps)
{
    Drift::Offset offset;
    for (int leg = 0; steps > 0; ++leg) {
        const int length = std::min(leg / 2 + 1, steps);
        (leg & 1 ? offset.y : offset.x) += leg & 2 ? -length : length;
        steps -= length;
    }
    return offset;
}

}  // namespace

void Drift::update(uint32_t dtMs)
{
    _elapsed += dtMs;
    if (_elapsed < StepMs) return;
    _elapsed = 0;
    _step    = (_step + 1) % (2 * Steps);
    _offset  = spiral(_step <= Steps ? _step : 2 * Steps - _step);
}

}  // namespace talk
