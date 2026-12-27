/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/core/animator.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace talk {

/**
 * @brief Many values that ease with the same spring. Moves like mcui::core::SpringState, but that one calculates in
 * double precision, which takes this processor several milliseconds for a whole look.
 */
template <std::size_t Count>
class SpringBank {
public:
    using Values = std::array<float, Count>;

    void setTarget(const Values& target)
    {
        _target = target;
    }
    // Goes there at once.
    void snapTo(const Values& values)
    {
        _target = _values = values;
        _speed            = {};
    }
    const Values& values() const
    {
        return _values;
    }

    void step(uint32_t dtMs, const mcui::core::SpringConfig& spring)
    {
        constexpr uint32_t MaxStepMs = 10;  // Stable, and close to the exact motion, for every spring in theme.h.

        const uint32_t steps = (dtMs + MaxStepMs - 1) / MaxStepMs;
        const float seconds  = steps > 0 ? dtMs / 1000.0f / steps : 0.0f;
        for (uint32_t step = 0; step < steps; ++step) {
            for (std::size_t i = 0; i < Count; ++i) {
                _speed[i] += ((_target[i] - _values[i]) * spring.stiffness - _speed[i] * spring.damping) * seconds;
                _values[i] += _speed[i] * seconds;
            }
        }
        for (std::size_t i = 0; i < Count; ++i) {
            if (std::fabs(_target[i] - _values[i]) > spring.rest_epsilon ||
                std::fabs(_speed[i]) > spring.rest_epsilon) {
                continue;
            }
            _values[i] = _target[i];
            _speed[i]  = 0.0f;
        }
    }

private:
    Values _target{};
    Values _values{};
    Values _speed{};
};

}  // namespace talk
