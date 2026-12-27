/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "painter.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

using namespace mcui::render;

namespace talk {
namespace {

constexpr int Size       = theme::ScreenSize;
constexpr float Radius   = Size / 2.0f;
constexpr Rect Screen    = {0, 0, Size, Size};
constexpr uint8_t Hidden = 255;

Rect visible_part(const DrawCmd& command)
{
    return command.bounds.Intersect(command.clip).Intersect(Screen);
}

void clear(const Surface& target)
{
    static_assert(theme::Background.r == 0 && theme::Background.g == 0 && theme::Background.b == 0);
    const int bytes  = target.width * BytesPerPixel(target.format);
    const bool whole = target.EffectiveStrideBytes() == bytes;
    for (int y = 0; y < (whole ? 1 : target.height); ++y) {
        std::memset(target.RowBytes(y), 0, whole ? bytes * target.height : bytes);
    }
}

// Returns the number of pixels it covers.
uint32_t draw_command(MaskRasterizer& rasterizer, const DrawCmd& command, const Surface& target, const Rect& area)
{
    const Rect part = area.Intersect(command.clip).Intersect(command.bounds);
    if (part.Empty()) return 0;
    rasterizer.drawInside(target, {area.x, area.y}, part, command);
    return part.Area();
}

}  // namespace

Painter::Painter(IDisplayBackend& display, const std::array<Surface, 2>& strips, MaskRasterizer& rasterizer)
    : _display(display), _strips(strips), _rasterizer(rasterizer)
{
    // From the middle of the screen to the nearest and to the farthest place in a cell, along one axis.
    const auto near = [](int cell) {
        const float from = cell * Cell - Radius, to = from + Cell;
        return from <= 0.0f && to >= 0.0f ? 0.0f : std::min(std::fabs(from), std::fabs(to));
    };
    const auto far = [](int cell) {
        const float from = cell * Cell - Radius;
        return std::max(std::fabs(from), std::fabs(from + Cell));
    };
    for (int y = 0; y < Count; ++y) {
        const float half = std::sqrt(std::max(0.0f, Radius * Radius - near(y) * near(y)));
        _rows[y].left    = int16_t(std::max(0, int(Radius - half) & ~1));
        for (int x = 0; x < Count; ++x) {
            const bool hidden = std::hypot(near(x), near(y)) >= Radius;
            const float depth = std::max(0.0f, Radius - std::hypot(far(x), far(y)));
            _rows[y].depth[x] = hidden ? Hidden : uint8_t(std::min(depth, Hidden - 1.0f));
        }
    }
}

void Painter::mark(const DrawCmd& command)
{
    const Rect area = visible_part(command);
    if (area.Empty()) return;
    const int first     = area.x / Cell;
    const int last      = (area.Right() - 1) / Cell;
    const uint32_t bits = (~0u >> (31 - (last - first))) << first;
    for (int y = area.y / Cell; y <= (area.Bottom() - 1) / Cell; ++y) _marked[y] |= bits;
}

void Painter::sortIntoRows(const DisplayList& list)
{
    for (auto& row : _touching) row.fill(0);
    for (std::size_t i = 0; i < list.Count(); ++i) {
        const Rect area = visible_part(list.Data()[i]);
        if (area.Empty()) continue;
        for (int y = area.y / Cell; y <= (area.Bottom() - 1) / Cell; ++y) _touching[y][i / 32] |= 1u << (i % 32);
    }
}

FrameStats Painter::paint(const DisplayList& before, const DisplayList& now, const Rim& rim)
{
    if (const auto status = _rasterizer.PrepareFrame(now, Screen); status != RenderStatus::kOk)
        return {.status = status};

    _marked.fill(_all ? ~0u >> (32 - Count) : 0u);
    if (!_all) {
        const DrawCmd* old           = before.Data();
        const DrawCmd* const old_end = old + before.Count();
        for (std::size_t i = 0; i < now.Count(); ++i) {
            const DrawCmd& command = now.Data()[i];
            for (; old != old_end && old->id < command.id; ++old) mark(*old);
            if (old != old_end && old->id == command.id) {
                const DrawCmd& same = *old++;
                if (DrawCmdContentEquals(same, command)) continue;
                mark(same);
            }
            mark(command);
        }
        for (; old != old_end; ++old) mark(*old);
        for (int y = 0; y < Count; ++y) {
            const int depth = rim.changedDepth(y);
            if (depth == 0) continue;
            for (int x = 0; x < Count; ++x) _marked[y] |= uint32_t(_rows[y].depth[x] < depth) << x;
        }
    }
    sortIntoRows(now);

    FrameStats stats{.cmd_count = uint32_t(now.Count()), .full_frame = _all, .status = RenderStatus::kIdle};
    for (int row = 0; row < Count; ++row) {
        const int16_t top    = row * Cell;
        const int16_t height = std::min(Cell, Size - top);
        for (uint32_t bits = _marked[row]; bits != 0;) {
            const int first = std::countr_zero(bits);
            int end         = first;
            for (;;) {
                end += std::countr_one(bits >> end);
                const uint32_t rest = end < 32 ? bits >> end : 0;
                const int gap       = rest ? std::countr_zero(rest) : 32;
                if (gap > JoinCells) break;
                end += gap;
            }
            bits = end < 32 ? bits >> end << end : 0;

            // Nothing outside the round screen needs to be sent.
            const int border = _all ? 0 : _rows[row].left;
            const int left   = std::max(first * Cell, border);
            const int right  = std::min(end * Cell, Size - border);
            if (left >= right) continue;
            const Rect area{int16_t(left), top, int16_t(right - left), height};

            if (stats.status == RenderStatus::kIdle) {
                stats.status = RenderStatus::kOk;
                _display.BeginFrame(Screen);
            }
            const Surface& strip = _strips[_second];
            const Surface target = Surface::FromBytes(strip.BytesData(), area.width, area.height,
                                                      area.width * BytesPerPixel(strip.format), strip.format);
            _second              = !_second;
            _display.WaitSurfaceReady(target);
            clear(target);
            rim.draw(target, {area.x, area.y}, area);
            for (std::size_t word = 0; word < _touching[row].size(); ++word) {
                for (uint32_t rest = _touching[row][word]; rest != 0; rest &= rest - 1) {
                    const DrawCmd& command = now.Data()[word * 32 + std::countr_zero(rest)];
                    stats.replayed_pixels += draw_command(_rasterizer, command, target, area);
                }
            }
            _display.Present(area, target);
            stats.dirty_pixels += area.Area();
            ++stats.dirty_rect_count;
        }
    }
    if (stats.status == RenderStatus::kOk) _display.EndFrame();
    _all = false;
    return stats;
}

uint32_t Painter::drawArea(MaskRasterizer& rasterizer, const DisplayList& list, const Rim* rim, const Surface& target,
                           const Rect& area)
{
    clear(target);
    if (rim) rim->draw(target, {area.x, area.y}, area);
    uint32_t pixels = 0;
    for (std::size_t i = 0; i < list.Count(); ++i) pixels += draw_command(rasterizer, list.Data()[i], target, area);
    return pixels;
}

}  // namespace talk
