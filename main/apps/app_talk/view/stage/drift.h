/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>

namespace talk {

/**
 * @brief Moves the whole picture very slowly, so that its edges do not burn in.
 *
 * It walks a square spiral out from the centre through every place within Range, and back the same way. Each step moves
 * one pixel along one axis, because it repaints the whole picture.
 */
class Drift {
public:
    struct Offset {
        int x = 0;
        int y = 0;
    };
    static constexpr int Range       = 3;  // Pixels to each side.
    static constexpr int Steps       = (2 * Range + 1) * (2 * Range + 1) - 1;
    static constexpr uint32_t StepMs = 20 * 1000;  // Out and back takes 32 minutes.

    // Call it only while the picture may move. Otherwise the drift waits where it is.
    void update(uint32_t dtMs);

    Offset offset() const
    {
        return _offset;
    }

private:
    Offset _offset;
    uint32_t _elapsed = 0;
    int _step         = 0;
};

}  // namespace talk
