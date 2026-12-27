/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../spring.h"
#include <algorithm>
#include <cmath>

namespace talk {

/**
 * @brief Replaces one content with another: the old one drifts up and fades, then the new one comes from below and
 * carries on the same movement.
 *
 * Only one content is ever visible. A change halfway starts from what is visible, and only the latest content follows.
 */
template <typename Content>
class Swap {
public:
    void show(Content content)
    {
        _next = content;
        aim();
    }

    // How far the content begins to leave without going, 0..1.
    void lean(float amount)
    {
        _rest = -amount;
        aim();
    }

    void update(uint32_t dtMs, const mcui::core::SpringConfig& spring)
    {
        const float before = _place.value;
        const float reach  = MaxSpeed * dtMs / 1000.0f;
        _place.Step(dtMs, spring);
        _place.value    = std::clamp(_place.value, before - reach, before + reach);
        _place.velocity = std::clamp(_place.velocity, -MaxSpeed, MaxSpeed);
        if (_next == _shown || opacity() > 0.0f) return;
        // Invisible now, so the new content can start below unseen. The speed stays if it leads upwards.
        _shown          = _next;
        _place.value    = _place.value < 0.0f ? std::max(_place.value + 2.0f, 0.0f) : 1.0f;
        _place.velocity = std::min(_place.velocity, 0.0f);
        aim();
    }

    const Content& shown() const
    {
        return _shown;
    }
    float opacity() const
    {
        return std::max(1.0f - std::fabs(_place.value), 0.0f);
    }
    // -1..1 while visible, 0 at rest. Positive is below.
    float place() const
    {
        return _place.value;
    }

private:
    // Far beyond the edge of visibility at 1, so that the old content leaves quickly.
    static constexpr float Away = 2.2f;
    // Per second. Springs that are pushed again and again would otherwise replace a text within one frame.
    static constexpr float MaxSpeed = 22.0f;

    void aim()
    {
        if (_next == _shown) {
            _place.SetTarget(_rest);
        } else {
            // One that has hardly arrived sinks back. Otherwise it would flash on its way through.
            _place.SetTarget(_place.value > 0.5f ? Away : -Away);
        }
    }

    Content _shown{};
    Content _next{};
    float _rest = 0.0f;
    Spring _place{.value = 1.0f, .target = 1.0f};  // Starts invisible.
};

}  // namespace talk
