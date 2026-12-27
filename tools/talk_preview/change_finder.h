/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "picture_checks.h"
#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace preview {

/**
 * @brief Finds what pops: how much of the picture changes from one frame to the next that motion does not explain.
 *
 * A change is compared with the most light that the same place has within 150 ms before or after it. So a text that
 * appears at once changes by 100%, and one that fades in evenly over 5 frames by 20%.
 */
class ChangeFinder {
public:
    struct Worst {
        float change = 0;  // 1 = everything at once.
        uint32_t ms  = 0;
        int x        = 0;  // The middle of the region.
        int y        = 0;
    };

    ChangeFinder();

    // "comparable": the frame before was one sixtieth of a second ago. "voice": the visual moves with the voice.
    void add(const Screen& screen, uint32_t ms, bool comparable, bool voice);
    void finish();

    const Worst& region() const
    {
        return _region;
    }
    const Worst& whole() const
    {
        return _whole;
    }
    // Of the regions of the visual while there is a voice. The others leave these out.
    const Worst& voice() const
    {
        return _voice;
    }
    // The pictures around the worst change of a region.
    const Screen& before() const
    {
        return _before;
    }
    const Screen& after() const
    {
        return _after;
    }

private:
    static constexpr int Reach = 9;  // Frames, 150 ms.

    struct Place {
        int x;
        int y;
        bool text;
    };
    struct Frame {
        Screen screen;
        uint32_t ms;
        bool comparable;
        bool voice;
        std::vector<float> light;    // Of each region.
        std::vector<float> changed;  // What motion does not explain.
        float total_light;
    };

    std::vector<Place> _places;
    std::deque<Frame> _frames;  // The one to judge has up to Reach others on either side.
    std::size_t _next = 1;      // The one to judge.
    Worst _region;
    Worst _whole;
    Worst _voice;
    Screen _before;
    Screen _after;

    void judge(std::size_t index);
};

}  // namespace preview
