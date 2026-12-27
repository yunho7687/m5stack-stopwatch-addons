/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/core/animator.h>
#include <cmath>
#include <cstdint>

namespace talk {

/**
 * @brief Moves like mcui::core::SpringState, but that one calculates in double precision, which this processor can
 * only do in software. The springs of one frame would take a good part of a millisecond.
 */
struct Spring {
    float value    = 0.0f;
    float velocity = 0.0f;
    float target   = 0.0f;
    bool active    = false;

    void SetTarget(float newTarget)
    {
        target = newTarget;
        active = value != target || velocity != 0.0f;
    }
    void SnapTo(float newValue)
    {
        value = target = newValue;
        velocity       = 0.0f;
        active         = false;
    }
    void Step(uint32_t dtMs, const mcui::core::SpringConfig& config)
    {
        constexpr uint32_t MaxStepMs = 10;  // Stable for every spring of this app.

        if (!active) return;
        if (atRest(config)) return SnapTo(target);
        const uint32_t steps = (dtMs + MaxStepMs - 1) / MaxStepMs;
        const float seconds  = steps > 0 ? dtMs * 0.001f / steps : 0.0f;
        for (uint32_t step = 0; step < steps; ++step) {
            velocity += ((target - value) * config.stiffness - velocity * config.damping) * seconds;
            value += velocity * seconds;
            if (atRest(config)) return SnapTo(target);
        }
    }

private:
    bool atRest(const mcui::core::SpringConfig& config) const
    {
        return std::fabs(target - value) <= config.rest_epsilon && std::fabs(velocity) <= config.rest_epsilon;
    }
};

}  // namespace talk
