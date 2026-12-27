/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace preview {

/**
 * @brief One picture on a sheet: the round screen with two lines of text under it.
 */
struct Shot {
    std::string title;
    std::string detail;
    bool marked = false;  // Draws the title in yellow.
    int size    = 0;
    std::vector<uint16_t> pixels;
};

// Scales a 466x466 picture to size x size and draws the edge of the round screen. Pixels that are lit outside the edge
// stay visible.
Shot make_shot(const std::vector<uint16_t>& screen, int size, std::string title, std::string detail,
               bool marked = false);

// Writes <name>.png, or <name>-1.png, <name>-2.png and so on, with at most "rows" rows each.
bool write_sheets(const std::filesystem::path& directory, const std::string& name, const std::vector<Shot>& shots,
                  int columns, int rows);

bool write_png(const std::filesystem::path& file, int width, int height, const uint16_t* rgb565);

}  // namespace preview
