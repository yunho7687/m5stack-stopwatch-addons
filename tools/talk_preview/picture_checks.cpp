/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "picture_checks.h"
#include <view/theme.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace theme = talk::theme;

namespace preview {
namespace {

constexpr int Size       = theme::ScreenSize;
constexpr int TextTop    = theme::TextTop;
constexpr int LitLevel   = 24;  // Of 255. Darker than this cannot be seen next to anything else.
constexpr int EdgeMargin = 4;
constexpr int MaxDrift   = 8;

float edge_distance(int x, int y)
{
    return Size / 2.0f - std::hypot(x + 0.5f - Size / 2.0f, y + 0.5f - Size / 2.0f);
}

}  // namespace

int count_outside(const Screen& screen)
{
    // For each row, how many pixels on either side must be dark.
    static const auto Margins = [] {
        std::array<int, Size> margins{};
        for (int y = 0; y < Size; ++y) {
            while (margins[y] < Size / 2 && edge_distance(margins[y], y) < EdgeMargin) ++margins[y];
        }
        return margins;
    }();
    int count = 0;
    for (int y = 0; y < Size; ++y) {
        const uint16_t* row = screen.data() + y * Size;
        for (int x = 0; x < Margins[y]; ++x) {
            count += (unpack(row[x]).light() > LitLevel) + (unpack(row[Size - 1 - x]).light() > LitLevel);
        }
    }
    return count;
}

int count_different(const Screen& a, const Screen& b)
{
    int count = 0;
    for (std::size_t i = 0; i < a.size(); ++i) count += a[i] != b[i];
    return count;
}

int compare_text(const Screen& a, const Screen& b)
{
    int best = INT32_MAX;
    for (int dy = -MaxDrift; dy <= MaxDrift && best > 0; ++dy) {
        for (int dx = -MaxDrift; dx <= MaxDrift && best > 0; ++dx) {
            int count = 0;
            for (int y = TextTop + MaxDrift; y < Size - MaxDrift && count < best; ++y) {
                for (int x = MaxDrift; x < Size - MaxDrift; ++x) {
                    // One step of RGB565 may come from a spring that stops just before its target.
                    count += difference(a[y * Size + x], b[(y + dy) * Size + x + dx]) > 9;
                }
            }
            best = std::min(best, count);
        }
    }
    return best;
}

float total_light(const Screen& screen)
{
    float sum = 0;
    for (const uint16_t pixel : screen) sum += unpack(pixel).light();
    return sum / (255.0f * Size * Size);
}

BurnIn::BurnIn() : _light(Size * Size * 3), _always_lit(Size * Size, 1)
{
}

void BurnIn::add(const Screen& screen, int brightness, uint32_t ms)
{
    // The panel turns a colour value into light with a gamma of 2.2. Its brightness is taken as proportional.
    static const auto Light = [] {
        std::array<float, 256> light{};
        for (int i = 0; i < 256; ++i) light[i] = std::pow(i / 255.0f, 2.2f);
        return light;
    }();
    const float weight = ms * brightness / 100.0f;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        const Pixel pixel = unpack(screen[i]);
        if (brightness == 0 || pixel.light() <= LitLevel) _always_lit[i] = 0;
        if (screen[i] == 0) continue;
        _light[3 * i] += Light[pixel.r] * weight;
        _light[3 * i + 1] += Light[pixel.g] * weight;
        _light[3 * i + 2] += Light[pixel.b] * weight;
    }
    _ms += ms;
    _brightness = std::min(_brightness, brightness);
}

BurnIn::Report BurnIn::report() const
{
    Report report;
    if (_ms == 0) return report;
    const auto brightest = std::max_element(_light.begin(), _light.end());
    const int index      = (brightest - _light.begin()) / 3;
    report.highest       = *brightest / _ms;
    report.x             = index % Size;
    report.y             = index / Size;
    double sum           = 0;
    for (const float light : _light) sum += light;
    report.average = sum / _ms / _light.size();
    int lit = 0, round = 0;
    for (int i = 0; i < Size * Size; ++i) {
        if (edge_distance(i % Size, i / Size) < 0) continue;
        ++round;
        lit += _always_lit[i];
    }
    report.always_lit = float(lit) / round;
    report.brightness = _brightness;
    return report;
}

}  // namespace preview
