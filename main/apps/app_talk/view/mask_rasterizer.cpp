/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "mask_rasterizer.h"
#include <mooncake_ui/render/font.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numbers>

using namespace mcui::render;

namespace talk {
namespace {

constexpr uint32_t div255(uint32_t value)
{
    value += 128;
    return (value + (value >> 8)) >> 8;
}

constexpr uint16_t swap(uint16_t value)
{
    return uint16_t(value << 8 | value >> 8);
}

constexpr uint16_t pack(uint32_t red, uint32_t green, uint32_t blue)
{
    return uint16_t((red & 0xF8) << 8 | (green & 0xFC) << 3 | blue >> 3);
}

template <bool Swapped>
uint16_t blend_over(uint16_t below, Color color, uint32_t alpha)
{
    const uint32_t pixel = Swapped ? swap(below) : below;
    const uint32_t rest  = 255 - alpha;
    const uint32_t r = pixel >> 11, g = pixel >> 5 & 0x3F, b = pixel & 0x1F;
    const uint16_t mixed =
        pack(div255(color.r * alpha + (r << 3 | r >> 2) * rest), div255(color.g * alpha + (g << 2 | g >> 4) * rest),
             div255(color.b * alpha + (b << 3 | b >> 2) * rest));
    return Swapped ? swap(mixed) : mixed;
}

// One colour with any coverage. Nearly everything is drawn on black, where red and blue need one multiplication only.
template <bool Swapped>
class Ink {
public:
    explicit Ink(Color color) : _color(color), _red_blue(color.r << 16 | color.b), _green(color.g)
    {
        const uint16_t solid = pack(color.r, color.g, color.b);
        _full                = Swapped ? swap(solid) : solid;
    }
    uint16_t full() const
    {
        return _full;
    }
    uint16_t over(uint16_t below, uint32_t alpha) const
    {
        if (below != 0) return blend_over<Swapped>(below, _color, alpha);
        const uint32_t part     = alpha + (alpha >> 7);  // 0..256
        const uint32_t red_blue = _red_blue * part;
        const uint32_t green    = _green * part;
        const uint16_t mixed    = uint16_t(red_blue >> 27 << 11 | green >> 10 << 5 | (red_blue & 0xFFFF) >> 11);
        return Swapped ? swap(mixed) : mixed;
    }

private:
    const Color _color;
    const uint32_t _red_blue;
    const uint32_t _green;
    uint16_t _full;
};

// A mask at its own size.
class PlainMask {
public:
    explicit PlainMask(const DrawCmd& cmd) : _mask(cmd.payload.alpha_mask)
    {
    }
    Rect bounds() const
    {
        return {_mask.dst.x, _mask.dst.y, _mask.src_w, _mask.src_h};
    }
    void startRow(int x, int y)
    {
        _next = _mask.mask_data + (y - _mask.dst.y) * _mask.src_stride_bytes + (x - _mask.dst.x);
    }
    uint32_t next()
    {
        return *_next++;
    }

private:
    const decltype(DrawCmd{}.payload.alpha_mask)& _mask;
    const uint8_t* _next = nullptr;
};

// One character of a font with 4 bits per pixel.
class GlyphMask {
public:
    GlyphMask(const BitmapFont& font, const Glyph& glyph, Point pen)
        : _bitmap(font.bitmap_data + glyph.bitmap_offset),
          _row_bytes((glyph.width + 1) / 2),
          _bounds{int16_t(pen.x + glyph.x_offset), int16_t(pen.y + font.baseline + glyph.y_offset), glyph.width,
                  glyph.height}
    {
    }
    Rect bounds() const
    {
        return _bounds;
    }
    void startRow(int x, int y)
    {
        _row    = _bitmap + (y - _bounds.y) * _row_bytes;
        _column = x - _bounds.x;
    }
    uint32_t next()
    {
        const uint32_t pair  = _row[_column / 2];
        const uint32_t alpha = _column % 2 == 0 ? pair >> 4 : pair & 0x0F;
        ++_column;
        return alpha * 17;
    }

private:
    const uint8_t* _bitmap;
    int _row_bytes;
    Rect _bounds;
    const uint8_t* _row = nullptr;
    unsigned _column    = 0;
};

// A larger or smaller mask, smoothed between its pixels. Positions are in 1/65536 of a pixel of the mask.
class ScaledMask {
public:
    explicit ScaledMask(const DrawCmd& cmd)
        : _mask(cmd.payload.blit_surface.src), _place(cmd.payload.blit_surface.transform), _step_x(One / _place.a)
    {
    }
    static bool fits(const DrawCmd& cmd)
    {
        const auto& blit  = cmd.payload.blit_surface;
        const auto& place = blit.transform;
        return blit.src.format == PixelFormat::kAlpha8 && blit.src.Valid() && blit.opacity == 255 &&
               blit.sample_mode == SampleMode::kBilinear && blit.edge_mode == EdgeMode::kTransparent &&
               place.b == 0.0f && place.c == 0.0f && place.a > 0.1f && place.d > 0.1f;
    }

    // Calls paint(first, end, alpha) for the visible pixels between x and end, in runs of the same alpha.
    template <typename Paint>
    void visitRow(int x, int end, int y, const Paint& paint) const
    {
        const int down       = int(((y + 0.5f - _place.ty) / _place.d - 0.5f) * One);
        const int row        = down >> 16;
        const uint8_t* upper = row >= 0 && row < _mask.height ? bytes(row) : nullptr;
        const uint8_t* lower = row >= -1 && row < _mask.height - 1 ? bytes(row + 1) : nullptr;
        if (!upper && !lower) return;
        const uint32_t low_part  = (down & 0xFFFF) >> 8;
        const uint32_t high_part = 256 - low_part;
        int across               = int(((x + 0.5f - _place.tx) / _place.a - 0.5f) * One);
        const int last           = _mask.width - 1;
        while (x < end) {
            const int column = across >> 16;
            if (column < -1 || column > last) {
                if (column > last) return;
                ++x;
                across += _step_x;
                continue;
            }
            const uint32_t a = upper && column >= 0 ? upper[column] : 0,
                           b = upper && column < last ? upper[column + 1] : 0;
            const uint32_t c = lower && column >= 0 ? lower[column] : 0,
                           d = lower && column < last ? lower[column + 1] : 0;
            // Most of a mask is empty or solid. Look how far that goes on, and take it in one step.
            const uint32_t any = a | b | c | d;
            if (any == 0 || (a & b & c & d) == 255) {
                int same = column + 1;
                while (same < last && (upper ? upper[same + 1] : 0) == a && (lower ? lower[same + 1] : 0) == a) ++same;
                // Everything between column and same has this alpha: for all pixels that are sampled left of same.
                const int from  = x;
                const int count = std::min(end - x, std::max(1, int(((same << 16) - across + _step_x - 1) / _step_x)));
                x += count;
                across += count * _step_x;
                if (any != 0) paint(from, x, 255);
                continue;
            }
            const uint32_t right_part = (across & 0xFFFF) >> 8;
            const uint32_t above      = a * (256 - right_part) + b * right_part;
            const uint32_t below      = c * (256 - right_part) + d * right_part;
            const uint32_t alpha      = (above * high_part + below * low_part + 0x8000) >> 16;
            if (alpha != 0) paint(x, x + 1, alpha);
            ++x;
            across += _step_x;
        }
    }

private:
    static constexpr float One = 65536.0f;

    const SurfaceView& _mask;
    const Matrix2D& _place;
    const int _step_x;

    const uint8_t* bytes(int row) const
    {
        return static_cast<const uint8_t*>(_mask.data) + row * _mask.stride_bytes;
    }
};

// A line with round ends that runs down to the right at 45 degrees, between whole pixels. Across the line, the
// coverage depends on x - y only, so there is no square root except at the rim of the two ends.
class DiagonalLine {
public:
    explicit DiagonalLine(const DrawCmd& cmd)
        : _from(cmd.payload.line.p0),
          _length(cmd.payload.line.p1.x - cmd.payload.line.p0.x),
          _radius(cmd.payload.line.thickness * 0.5f)
    {
        while (_reach < int(_across.size()) - 1) {
            const uint8_t alpha = coverage(_reach * std::numbers::sqrt2_v<float> / 2);
            if (alpha == 0) break;
            if (alpha == 255) _solid = _reach;
            _across[_reach++] = alpha;
        }
    }
    static bool fits(const DrawCmd& cmd)
    {
        const auto& line = cmd.payload.line;
        return line.p1.x >= line.p0.x && line.p1.x - line.p0.x == line.p1.y - line.p0.y && line.thickness > 0 &&
               line.thickness <= 24;
    }

    template <typename Paint>
    void visitRow(int x, int end, int y, const Paint& paint) const
    {
        const int down = y - _from.y;
        // Inside the line itself, the way along it is within its length: 0 <= right + down + 1 <= 2 * length.
        const int first = std::max(down - _reach + 1, -down - 1);
        const int last  = std::min(down + _reach - 1, 2 * _length - down - 1);
        const int near  = int(_radius) + 1;
        const auto cap  = [&](int from, int to, int end_x, int end_y) {
            for (int right = std::max(from, x - _from.x); right < std::min(to, end - _from.x); ++right) {
                const float dx = right - end_x + 0.5f, dy = down - end_y + 0.5f;
                const float square = dx * dx + dy * dy;
                if (square >= (_radius + 0.5f) * (_radius + 0.5f)) continue;
                const uint32_t alpha = coverage(std::sqrt(square));
                if (alpha != 0) paint(_from.x + right, _from.x + right + 1, alpha);
            }
        };
        if (std::abs(down) <= near) cap(-near, std::min(near, -down - 1), 0, 0);
        for (int right = std::max(first, x - _from.x), stop = std::min(last + 1, end - _from.x); right < stop;) {
            const int off = std::abs(right - down);
            if (off <= _solid) {
                const int to = std::min(down + _solid + 1, stop);
                paint(_from.x + right, _from.x + to, 255);
                right = to;
            } else {
                paint(_from.x + right, _from.x + right + 1, _across[off]);
                ++right;
            }
        }
        if (std::abs(down - _length) <= near)
            cap(std::max(_length - near, 2 * _length - down), _length + near, _length, _length);
    }

private:
    const Point _from;
    const int _length;
    const float _radius;
    std::array<uint8_t, 24> _across;  // Coverage by the distance along a row.
    int _reach = 0;
    int _solid = -1;

    uint8_t coverage(float distance) const
    {
        return uint8_t(std::clamp(0.5f - (distance - _radius), 0.0f, 1.0f) * 255.0f + 0.5f);
    }
};

template <bool Swapped, typename Mask>
void draw_mask(const Surface& target, Point origin, const Rect& clip, Color color, Mask mask)
{
    const Ink<Swapped> ink(color);
    for (int y = clip.y; y < clip.Bottom(); ++y) {
        auto* pixel = reinterpret_cast<uint16_t*>(target.RowBytes(y - origin.y)) + (clip.x - origin.x);
        mask.startRow(clip.x, y);
        for (int left = clip.width; left > 0; --left, ++pixel) {
            const uint32_t alpha = mask.next();
            if (alpha == 0) continue;
            *pixel = alpha == 255 ? ink.full() : ink.over(*pixel, alpha);
        }
    }
}

template <bool Swapped, typename Shape>
void draw_runs(const Surface& target, Point origin, const Rect& clip, Color color, const Shape& shape)
{
    const Ink<Swapped> ink(color);
    for (int y = clip.y; y < clip.Bottom(); ++y) {
        auto* const line = reinterpret_cast<uint16_t*>(target.RowBytes(y - origin.y)) - origin.x;
        shape.visitRow(clip.x, clip.Right(), y, [&](int x, int end, uint32_t alpha) {
            if (alpha == 255) {
                std::fill(line + x, line + end, ink.full());
            } else {
                line[x] = ink.over(line[x], alpha);
            }
        });
    }
}

template <typename Shape>
void draw_runs(const Surface& target, Point origin, const Rect& clip, Color color, const Shape& shape)
{
    if (clip.Empty()) return;
    if (target.format == PixelFormat::kRgb565Swapped) {
        draw_runs<true>(target, origin, clip, color, shape);
    } else {
        draw_runs<false>(target, origin, clip, color, shape);
    }
}

template <typename Mask>
void draw_mask(const Surface& target, Point origin, const Rect& clip, Color color, const Mask& mask)
{
    if (clip.Empty()) return;
    if (target.format == PixelFormat::kRgb565Swapped) {
        draw_mask<true>(target, origin, clip, color, mask);
    } else {
        draw_mask<false>(target, origin, clip, color, mask);
    }
}

void draw_text(const Surface& target, Point origin, const Rect& clip, const DrawCmd& cmd)
{
    const auto& text = cmd.payload.text;
    Point pen        = text.origin;
    for (std::size_t cursor = 0; cursor < text.text_len;) {
        const Glyph* glyph = text.font->FindGlyph(DecodeUtf8Next(text.text, text.text_len, cursor));
        if (!glyph) continue;
        const GlyphMask mask(*text.font, *glyph, pen);
        draw_mask(target, origin, clip.Intersect(mask.bounds()), cmd.color, mask);
        pen.x += glyph->x_advance;
    }
}

}  // namespace

void MaskRasterizer::Draw(const Surface& target, const Point& target_origin, const Rect& clip_screen,
                          const DrawCmd& cmd, const IMaskSpanProvider* mask)
{
    if (mask != nullptr) return _normal.Draw(target, target_origin, clip_screen, cmd, mask);
    const Rect part = clip_screen.Intersect({target_origin.x, target_origin.y, target.width, target.height})
                          .Intersect(cmd.clip)
                          .Intersect(cmd.bounds);
    if (!part.Empty()) drawInside(target, target_origin, part, cmd);
}

void MaskRasterizer::drawInside(const Surface& target, const Point& target_origin, const Rect& part, const DrawCmd& cmd)
{
    const bool simple = cmd.color.a == 255 && cmd.alpha_mask == nullptr && cmd.blend_mode == BlendMode::kSrcOver &&
                        !cmd.dither &&
                        (target.format == PixelFormat::kRgb565Swapped || target.format == PixelFormat::kRgb565);
    if (simple && cmd.type == CmdType::kAlphaMask && cmd.payload.alpha_mask.bpp == 8) {
        draw_mask(target, target_origin, part, cmd.color, PlainMask(cmd));
    } else if (simple && cmd.type == CmdType::kBlitSurface && ScaledMask::fits(cmd)) {
        draw_runs(target, target_origin, part, cmd.color, ScaledMask(cmd));
    } else if (simple && cmd.type == CmdType::kLine && DiagonalLine::fits(cmd)) {
        draw_runs(target, target_origin, part, cmd.color, DiagonalLine(cmd));
    } else if (simple && cmd.type == CmdType::kText && cmd.payload.text.font && !cmd.payload.text.is_external &&
               cmd.payload.text.font->bpp == FontBpp::k4Bit) {
        draw_text(target, target_origin, part, cmd);
    } else {
        _normal.Draw(target, target_origin, part, cmd, nullptr);
    }
}

}  // namespace talk
