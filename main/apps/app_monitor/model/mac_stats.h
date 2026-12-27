/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace model {

/**
 * @brief What the Mac reports, once a second. A value that it could not read is not a number.
 */
struct MacStats {
    float cpu         = NAN;  // Percent.
    float gpu         = NAN;
    float cpuTemp     = NAN;  // Degrees Celsius, average of the sensors.
    float gpuTemp     = NAN;
    float memoryUsed  = NAN;  // GB.
    float memoryTotal = NAN;
    float power       = NAN;  // Watts, of the whole Mac.
};

// A line is "M1 cpu=74 gpu=98 ct=97 gt=84 mem=24.8 max=36 w=73.5" and a line feed. Any value may be missing, and names
// that are not known are skipped, so that the program on the Mac may be newer than the watch. Returns false, and leaves
// stats alone, if it is something else.
bool parseMacStats(std::string_view line, MacStats& stats);

/**
 * @brief Collects the bytes from the Mac into lines, and knows whether the last one is still true.
 */
class MacFeed {
public:
    static constexpr uint32_t FreshMs = 3500;  // Two lines may be missing.

    void receive(std::string_view bytes, uint32_t now);
    void reset();

    bool isFresh(uint32_t now) const
    {
        return _received && now - _time < FreshMs;
    }
    const MacStats& stats() const
    {
        return _stats;
    }

private:
    std::array<char, 200> _line{};
    std::size_t _length = 0;
    bool _too_long      = false;
    bool _received      = false;
    uint32_t _time      = 0;
    MacStats _stats;
};

}  // namespace model
