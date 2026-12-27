/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "change_finder.h"
#include <view/theme.h>
#include <algorithm>

namespace theme = talk::theme;

namespace preview {
namespace {

constexpr int Size    = theme::ScreenSize;
constexpr int Region  = 32;
constexpr int TextTop = theme::TextTop;

// Less light than this counts as this much, so that something faint may appear at once: a sixth of a white region, a
// hundredth of a white screen.
constexpr float FaintRegion = 40.0f * Region * Region;
constexpr float FaintScreen = 0.01f * 255 * Size * Size;

// A region above this is compared again with motion taken into account.
constexpr float WorthSearching = 0.15f;
// The fastest spring of the theme goes 18% of its way in one frame: 11 pixels when the visual grows by all of its 60.
// Text has only a short way to go.
constexpr int VisualMotion = 12;
constexpr int TextMotion   = 4;

// Of the region at (x, y) in "a" to the one at (x + dx, y + dy) in "b". Stops at "enough".
int region_difference(const Screen& a, const Screen& b, int x, int y, int dx, int dy, int enough)
{
    int sum = 0;
    for (int row = 0; row < Region && sum < enough; ++row) {
        const uint16_t* p = a.data() + (y + row) * Size + x;
        const uint16_t* q = b.data() + (y + row + dy) * Size + x + dx;
        for (int i = 0; i < Region; ++i) sum += difference(p[i], q[i]);
    }
    return sum;
}

// What is left when the region may have come from, or gone to, a place nearby.
int moved_difference(const Screen& a, const Screen& b, int x, int y, int reach, int still)
{
    int best      = still;
    const auto at = [&](int dx, int dy) {
        if (x + dx < 0 || y + dy < 0 || x + dx + Region > Size || y + dy + Region > Size) return;
        best = std::min(best, region_difference(a, b, x, y, dx, dy, best));
    };
    // From the middle outwards, because most things move little and a good start makes the rest quick.
    for (int ring = 1; ring <= reach; ++ring) {
        for (int i = -ring; i <= ring; ++i) {
            at(i, -ring);
            at(i, ring);
            at(-ring, i);
            at(ring, i);
        }
    }
    return best;
}

float region_light(const Screen& screen, int x, int y)
{
    int sum = 0;
    for (int row = y; row < y + Region; ++row) {
        for (int i = x; i < x + Region; ++i) sum += unpack(screen[row * Size + i]).light();
    }
    return sum;
}

}  // namespace

ChangeFinder::ChangeFinder()
{
    for (int left = 0; left < Size; left += Region) {
        const int x = std::min(left, Size - Region);
        for (int y = 0; y < TextTop; y += Region) _places.push_back({x, std::min(y, TextTop - Region), false});
        for (int y = TextTop; y < Size; y += Region) _places.push_back({x, std::min(y, Size - Region), true});
    }
}

void ChangeFinder::add(const Screen& screen, uint32_t ms, bool comparable, bool voice)
{
    if (_frames.empty()) {
        // The launcher has faded out, so the first frame follows a dark screen.
        _frames.push_back({Screen(screen.size()), ms, false, false, std::vector<float>(_places.size()),
                           std::vector<float>(_places.size()), 0});
    }
    Frame frame{screen, ms, comparable, voice, {}, {}, 0};
    const Frame& last = _frames.back();
    const bool same   = screen == last.screen;
    for (std::size_t i = 0; i < _places.size(); ++i) {
        const auto [x, y, text] = _places[i];
        const float light       = same ? last.light[i] : region_light(screen, x, y);
        int changed             = 0;
        if (comparable && !same) {
            changed = region_difference(last.screen, screen, x, y, 0, 0, INT32_MAX);
            if (changed > WorthSearching * std::max({light, last.light[i], FaintRegion})) {
                // Both ways, or something that vanishes would be explained by the black next to it.
                const int reach = text ? TextMotion : VisualMotion;
                changed         = std::max(moved_difference(screen, last.screen, x, y, reach, changed),
                                           moved_difference(last.screen, screen, x, y, reach, changed));
            }
        }
        frame.light.push_back(light);
        frame.changed.push_back(changed);
        frame.total_light += light;
    }
    _frames.push_back(std::move(frame));
    if (_frames.size() > _next + Reach) judge(_next++);
    if (_next > Reach + 1) {
        _frames.pop_front();
        --_next;
    }
}

void ChangeFinder::finish()
{
    while (_next < _frames.size()) judge(_next++);
}

void ChangeFinder::judge(std::size_t index)
{
    const Frame& frame = _frames[index];
    if (!frame.comparable) return;
    const std::size_t first = index > Reach ? index - Reach : 0;
    const std::size_t last  = std::min(index + Reach, _frames.size() - 1);
    float sum               = 0;
    for (std::size_t i = 0; i < _places.size(); ++i) {
        if (frame.changed[i] == 0) continue;
        float light = FaintRegion;
        for (std::size_t k = first; k <= last; ++k) light = std::max(light, _frames[k].light[i]);
        const auto& place  = _places[i];
        const bool visual  = frame.voice && !place.text;
        const float change = frame.changed[i] / light;
        Worst& worst       = visual ? _voice : _region;
        if (!visual) sum += frame.changed[i];
        if (change <= worst.change) continue;
        worst = {change, frame.ms, place.x + Region / 2, place.y + Region / 2};
        if (!visual) {
            _before = _frames[index - 1].screen;
            _after  = frame.screen;
        }
    }
    float light = FaintScreen;
    for (std::size_t k = first; k <= last; ++k) light = std::max(light, _frames[k].total_light);
    if (sum / light > _whole.change) _whole = {sum / light, frame.ms, 0, 0};
}

}  // namespace preview
