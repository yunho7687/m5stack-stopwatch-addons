/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/render/display_backend.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <algorithm>
#include <array>
#include <vector>

namespace preview {

/**
 * @brief The panel: keeps the picture and counts what the watch would send for a frame. Never allocates
 * after construction, so that it does not disturb the check for allocations.
 */
class Display final : public mcui::render::IDisplayBackend {
public:
    using Rect = mcui::render::Rect;

    explicit Display(int16_t size)
        : _size(size), _pixels(std::size_t(size) * size), _strips(2 * StripRows * std::size_t(size))
    {
    }

    std::array<mcui::render::Surface, 2> strips()
    {
        const auto surface = [this](int index) {
            return mcui::render::Surface{_strips.data() + index * StripRows * _size, _size, StripRows, _size};
        };
        return {surface(0), surface(1)};
    }
    mcui::render::DisplayCaps Caps() const override
    {
        return {.width = _size, .height = _size, .align_x = 2, .align_y = 2};
    }
    void Present(const Rect& area, const mcui::render::Surface& source) override
    {
        for (int16_t y = 0; y < area.height; ++y) {
            std::copy_n(source.RowPtr(y), area.width, _pixels.data() + (area.y + y) * _size + area.x);
        }
        _sent += area.Area();
        ++_pieces;
    }

    void clear_counts()
    {
        _sent = _pieces = 0;
    }
    int sent() const  // Pixels.
    {
        return _sent;
    }
    int pieces() const
    {
        return _pieces;
    }
    std::vector<uint16_t>& pixels()
    {
        return _pixels;
    }

private:
    static constexpr int16_t StripRows = 16;

    const int16_t _size;
    std::vector<uint16_t> _pixels;
    std::vector<uint16_t> _strips;
    int _sent   = 0;
    int _pieces = 0;
};

}  // namespace preview
