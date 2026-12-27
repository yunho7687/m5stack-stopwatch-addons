/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "sheet.h"
#include <LauncherTitleFont.h>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/frame_arena.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <view/theme.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>

using namespace mcui::render;

namespace preview {
namespace {

constexpr int ScreenSize    = talk::theme::ScreenSize;
constexpr int Gap           = 8;
constexpr int LabelHeight   = 46;
constexpr int HeaderHeight  = 32;
constexpr Color Paper       = Color::FromHex(0x20262C);
constexpr Color ScreenEdge  = Color::FromHex(0x606870);
constexpr Color LabelColor  = Color::FromHex(0xE8ECF0);
constexpr Color DetailColor = Color::FromHex(0x98A2AC);
constexpr Color MarkColor   = Color::FromHex(0xFFD040);

struct Rgb {
    float r = 0, g = 0, b = 0;
};

Rgb unpack(uint16_t pixel)
{
    return {(pixel >> 11) * 255 / 31.0f, ((pixel >> 5) & 63) * 255 / 63.0f, (pixel & 31) * 255 / 31.0f};
}

// The average of the square of the given size at (left, top).
Color average(const uint16_t* pixels, int width, int height, float left, float top, float size)
{
    const float right = std::min(left + size, float(width)), bottom = std::min(top + size, float(height));
    Rgb sum;
    for (int y = int(top); y < bottom; ++y) {
        const float high = std::min(bottom, y + 1.0f) - std::max(top, float(y));
        for (int x = int(left); x < right; ++x) {
            const float part = high * (std::min(right, x + 1.0f) - std::max(left, float(x))) / (size * size);
            const Rgb pixel  = unpack(pixels[y * width + x]);
            sum.r += pixel.r * part;
            sum.g += pixel.g * part;
            sum.b += pixel.b * part;
        }
    }
    return Color::FromRgb(std::min(255.0f, sum.r), std::min(255.0f, sum.g), std::min(255.0f, sum.b));
}

struct Sheet {
    int width;
    int height;
    std::vector<uint16_t> pixels;

    // The only stock font with every letter is too large, so it is drawn on the side and made smaller.
    void draw_text(int left, int top, int room, const std::string& text, Color color)
    {
        constexpr float Shrink = 1.5f;
        const Rect area{0, 0, int16_t(room * Shrink), int16_t(LauncherTitleFont.line_height)};
        std::vector<uint16_t> large(area.Area());
        std::array<DrawCmd, 1> storage;
        std::array<std::byte, 256> text_memory;
        FrameArena arena(text_memory.data(), text_memory.size());
        DisplayList list(storage.data(), storage.size());
        Canvas(list, area, &arena).Text(1, {0, 0}, text.c_str(), LauncherTitleFont, color);
        SoftwareRasterizer rasterizer;
        RenderToSurface(rasterizer, {large.data(), area.width, area.height, area.width}, list, Paper);
        for (int y = 0; y < int(area.height / Shrink); ++y) {
            for (int x = 0; x < room; ++x) {
                pixels[(top + y) * width + left + x] =
                    average(large.data(), area.width, area.height, x * Shrink, y * Shrink, Shrink).ToRgb565();
            }
        }
    }
};

}  // namespace

Shot make_shot(const std::vector<uint16_t>& screen, int size, std::string title, std::string detail, bool marked)
{
    Shot shot{std::move(title), std::move(detail), marked, size, std::vector<uint16_t>(size * size)};
    const float step = float(ScreenSize) / size;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            Color color          = average(screen.data(), ScreenSize, ScreenSize, x * step, y * step, step);
            const float distance = std::hypot(x + 0.5f - size / 2.0f, y + 0.5f - size / 2.0f) - size / 2.0f;
            if (distance > -0.5f) {
                const Color outside = distance < 1.0f ? ScreenEdge : Paper;
                color               = Color::FromRgb(std::max(color.r, outside.r), std::max(color.g, outside.g),
                                                     std::max(color.b, outside.b));
            }
            shot.pixels[y * size + x] = color.ToRgb565();
        }
    }
    return shot;
}

bool write_sheets(const std::filesystem::path& directory, const std::string& name, const std::vector<Shot>& shots,
                  int columns, int rows)
{
    // Pages of an earlier, longer run would be misleading.
    std::error_code ignored;
    std::filesystem::remove(directory / (name + ".png"), ignored);
    int old = 1;
    while (std::filesystem::remove(directory / (name + "-" + std::to_string(old) + ".png"), ignored)) ++old;
    if (shots.empty()) return true;

    const int per_page = columns * rows;
    const int pages    = (int(shots.size()) + per_page - 1) / per_page;
    const int cell     = shots.front().size;
    for (int page = 0; page < pages; ++page) {
        const int first  = page * per_page;
        const int count  = std::min(per_page, int(shots.size()) - first);
        const int across = std::min(columns, int(shots.size()));
        const int down   = (count + columns - 1) / columns;
        const int width  = Gap + across * (cell + Gap);
        const int height = HeaderHeight + down * (cell + LabelHeight);
        Sheet sheet{width, height, std::vector<uint16_t>(width * height, Paper.ToRgb565())};

        std::string header = name;
        if (pages > 1) header += "   " + std::to_string(page + 1) + " / " + std::to_string(pages);
        sheet.draw_text(Gap, 8, cell, header, LabelColor);
        for (int i = 0; i < count; ++i) {
            const Shot& shot = shots[first + i];
            const int x      = Gap + i % columns * (cell + Gap);
            const int y      = HeaderHeight + i / columns * (cell + LabelHeight);
            for (int row = 0; row < cell; ++row) {
                std::copy_n(shot.pixels.data() + row * cell, cell, sheet.pixels.data() + (y + row) * width + x);
            }
            sheet.draw_text(x + 4, y + cell + 2, cell - 4, shot.title, shot.marked ? MarkColor : LabelColor);
            sheet.draw_text(x + 4, y + cell + 21, cell - 4, shot.detail, DetailColor);
        }
        const std::string suffix = pages > 1 ? "-" + std::to_string(page + 1) : "";
        if (!write_png(directory / (name + suffix + ".png"), width, height, sheet.pixels.data())) return false;
    }
    return true;
}

bool write_png(const std::filesystem::path& file, int width, int height, const uint16_t* rgb565)
{
    std::vector<uint8_t> raw;
    raw.reserve(std::size_t(height) * (width * 3 + 1));
    for (int y = 0; y < height; ++y) {
        raw.push_back(1);  // Each byte is stored as the difference to the pixel on its left.
        std::array<uint8_t, 3> left{};
        for (int x = 0; x < width; ++x) {
            const Rgb color = unpack(*rgb565++);
            const std::array<uint8_t, 3> pixel{uint8_t(color.r + 0.5f), uint8_t(color.g + 0.5f),
                                               uint8_t(color.b + 0.5f)};
            for (int i = 0; i < 3; ++i) raw.push_back(pixel[i] - left[i]);
            left = pixel;
        }
    }
    uLongf size = compressBound(raw.size());
    std::vector<uint8_t> packed(size);
    if (compress2(packed.data(), &size, raw.data(), raw.size(), 3) != Z_OK) return false;

    const std::unique_ptr<std::FILE, int (*)(std::FILE*)> out(std::fopen(file.c_str(), "wb"), std::fclose);
    if (!out) return false;
    const auto put32 = [](uint8_t* to, uint32_t value) {
        for (int i = 0; i < 4; ++i) to[i] = value >> (24 - 8 * i);
    };
    const auto chunk = [&](const char* type, const uint8_t* data, std::size_t length) {
        uint8_t head[8], tail[4];
        put32(head, length);
        std::copy_n(type, 4, head + 4);
        const uLong type_sum = crc32(0, head + 4, 4);
        put32(tail, length > 0 ? crc32(type_sum, data, length) : type_sum);
        return std::fwrite(head, 1, 8, out.get()) == 8 && std::fwrite(data, 1, length, out.get()) == length &&
               std::fwrite(tail, 1, 4, out.get()) == 4;
    };
    constexpr uint8_t Signature[] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
    uint8_t header[13]            = {0, 0, 0, 0, 0, 0, 0, 0, 8, 2, 0, 0, 0};  // 8 bits, RGB.
    put32(header, width);
    put32(header + 4, height);
    return std::fwrite(Signature, 1, 8, out.get()) == 8 && chunk("IHDR", header, sizeof(header)) &&
           chunk("IDAT", packed.data(), size) && chunk("IEND", header, 0);
}

}  // namespace preview
