/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "change_finder.h"
#include "picture_checks.h"
#include "scenario.h"
#include "sheet.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace preview {

/**
 * @brief What one frame costs.
 */
struct Cost {
    float commands = 0;
    float painted  = 0;  // Pixels.
    float drawn    = 0;  // Pixels, counted once for every command that touches them.
    float push_ms  = 0;  // To send everything that changed to the panel of the watch.
    float cpu_us   = 0;  // TalkUi::update on this computer.
    bool steady    = false;
};

/**
 * @brief The frame with the most pixels of some kind.
 */
struct WorstCount {
    int pixels  = 0;
    uint32_t ms = 0;

    void add(int new_pixels, uint32_t new_ms)
    {
        if (new_pixels > pixels) *this = {new_pixels, new_ms};
    }
};

struct Result {
    const Scenario* scenario = nullptr;
    std::vector<std::string> failures;
    std::vector<std::string> remarks;  // Allowed, but a person should look at it.
    std::vector<Cost> costs;           // Of the frames at 60 fps.
    std::vector<Shot> shots;
    std::vector<Shot> worst_shots;  // Before and after the largest change of a region.
    Screen last_screen;
    int stage_commands  = 0;  // Most in one frame.
    int visual_commands = 0;
    int hints_commands  = 0;
    int status_commands = 0;

    ChangeFinder::Worst region;  // Changes between two frames.
    ChangeFinder::Worst whole;
    ChangeFinder::Worst voice;
    WorstCount outside;        // Lit pixels near or outside the edge.
    WorstCount stale;          // Pixels that a full repaint draws differently.
    int text_difference = -1;  // Pixels, compared with reaching the last state directly. -1: not compared.
    int allocations     = 0;
    int leave_ms        = -1;
    BurnIn::Report burn_in;  // Of long scenarios.
};

// With a directory, every frame at 60 fps is also saved there as <milliseconds>.png.
Result play(const Scenario& scenario, const std::filesystem::path& frames);

// Plays the scenario once more without any checks and fills in Cost::cpu_us. Call it while nothing else runs.
void time_frames(Result& result);

}  // namespace preview
