/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace preview {

using Screen = std::vector<uint16_t>;  // 466x466, RGB565.

struct Pixel {
    uint8_t r, g, b;

    int light() const
    {
        return std::max({r, g, b});
    }
};

inline Pixel unpack(uint16_t pixel)
{
    const int r = pixel >> 11, g = (pixel >> 5) & 63, b = pixel & 31;
    return {uint8_t(r << 3 | r >> 2), uint8_t(g << 2 | g >> 4), uint8_t(b << 3 | b >> 2)};
}

// Of the colour that differs most.
inline int difference(uint16_t a, uint16_t b)
{
    if (a == b) return 0;
    const Pixel p = unpack(a), q = unpack(b);
    return std::max({std::abs(p.r - q.r), std::abs(p.g - q.g), std::abs(p.b - q.b)});
}

// Lit pixels closer than 4 pixels to the edge of the round screen, or outside it.
int count_outside(const Screen& screen);

int count_different(const Screen& a, const Screen& b);

// Compares the text area. A slow drift of the whole picture is allowed. Returns the pixels that differ.
int compare_text(const Screen& a, const Screen& b);

// Light of the whole screen, 1 = all white.
float total_light(const Screen& screen);

/**
 * @brief How much light each pixel gave over a long time, which is what ages an AMOLED.
 */
class BurnIn {
public:
    BurnIn();
    void add(const Screen& screen, int brightness, uint32_t ms);

    struct Report {
        float highest    = 0;  // Average of the brightest pixel, 1 = always white at full brightness.
        int x            = 0;
        int y            = 0;
        float average    = 0;  // Of the whole screen.
        float always_lit = 0;  // Share of the round screen.
        int brightness   = 0;  // The lowest of the panel.
    };
    Report report() const;

private:
    std::vector<float> _light;  // Three colours for each pixel.
    std::vector<uint8_t> _always_lit;
    float _ms       = 0;
    int _brightness = 100;
};

}  // namespace preview
