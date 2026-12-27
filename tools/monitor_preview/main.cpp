/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Plays the Monitor screen through its states, saves a sheet of pictures and checks them.
// Usage: monitor_preview <output directory>
// The exit code is 1 when a check fails.
#include <apps/app_monitor/view/monitor_ui.h>
#include <display.h>
#include <sheet.h>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using monitor::Mode;

namespace {

constexpr int ScreenSize = 466;
constexpr float Edge     = ScreenSize / 2.0f - 3.0f;  // Nothing may be lit outside this radius.

int failures = 0;

void check(bool passed, const std::string& what)
{
    if (passed) return;
    ++failures;
    std::printf("FAILED %s\n", what.c_str());
}

struct Player {
    preview::Display display{ScreenSize};
    std::unique_ptr<monitor::MonitorUi> ui = std::make_unique<monitor::MonitorUi>(display, display.strips());
    monitor::State state;
    long painted = 0;

    void run(uint32_t ms)
    {
        for (const uint32_t end = state.now + ms; state.now < end;) {
            state.now += 16;
            state.idleMs += 16;
            display.clear_counts();
            ui->update(state);
            painted += display.sent();
        }
    }
    void line(const char* text)
    {
        state.mode = Mode::Live;
        check(model::parseMacStats(text, state.stats), text);
    }
    int lit_outside()
    {
        int count = 0;
        for (int y = 0; y < ScreenSize; ++y) {
            for (int x = 0; x < ScreenSize; ++x) {
                const float distance = std::hypot(x + 0.5f - ScreenSize / 2.0f, y + 0.5f - ScreenSize / 2.0f);
                count += distance > Edge && display.pixels()[y * ScreenSize + x] != 0;
            }
        }
        return count;
    }
    // Pixels that a full repaint draws differently.
    int stale()
    {
        const auto before = display.pixels();
        ui->compositor().InvalidateAll();
        ui->update(state);  // No time passes.
        int count = 0;
        for (std::size_t i = 0; i < before.size(); ++i) count += before[i] != display.pixels()[i];
        return count;
    }
};

}  // namespace

int main(int count, char** arguments)
{
    if (count != 2) return 2;
    std::filesystem::create_directories(arguments[1]);
    std::vector<preview::Shot> shots;

    const auto shoot = [&](Player& player, const std::string& name) {
        check(player.lit_outside() == 0, name + ": lit outside the round screen");
        const int stale = player.stale();
        check(stale == 0, name + ": " + std::to_string(stale) + " stale pixels");
        shots.push_back(preview::make_shot(player.display.pixels(), ScreenSize, name, ""));
    };
    const auto live = [&](const char* name, const char* line) {
        Player player;
        player.line(line);
        player.run(3000);
        shoot(player, name);
    };
    live("High load", "M1 cpu=74 gpu=98 ct=97 gt=84 mem=24.8 max=36 w=73.5");
    live("Idle", "M1 cpu=6 gpu=0 ct=44 gt=41 mem=9.6 max=36 w=6.2");
    live("Widest", "M1 cpu=100 gpu=100 ct=108 gt=100 mem=128.0 max=192 w=188.8");
    live("No sensors", "M1 cpu=31 mem=9.6 max=16");

    for (const auto& [mode, name] : {std::pair{Mode::Starting, "Starting"},
                                     {Mode::Waiting, "Waiting"},
                                     {Mode::NotConnected, "Not connected"},
                                     {Mode::Asleep, "Asleep"},
                                     {Mode::Failed, "Failed"}}) {
        Player player;
        player.state.mode = mode;
        player.run(3000);
        shoot(player, name);
    }

    {
        Player player;
        player.state.mode = Mode::Waiting;
        player.run(2000);
        player.line("M1 cpu=74 gpu=98 ct=97 gt=84 mem=24.8 max=36 w=73.5");
        player.run(250);
        shoot(player, "Waiting to live, 0.25 s");
        player.run(3000);
        // Eight hours: the picture must have moved through every place without touching the edge.
        int outside = 0;
        for (int minute = 0; minute < 8 * 60; ++minute) {
            player.run(60 * 1000);
            outside += player.lit_outside();
        }
        check(outside == 0, "eight hours: lit outside the round screen");
        check(player.stale() == 0, "eight hours: stale pixels");
        check(player.ui->brightness() < 60, "eight hours: the panel has dimmed");

        player.painted = 0;
        player.run(1000);
        check(player.painted == 0, "nothing may be painted while nothing changes");
        for (int i = 0; i < 10; ++i) {
            char line[80];
            std::snprintf(line, sizeof(line), "M1 cpu=%d gpu=%d ct=%d w=%d mem=20 max=36", 40 + i % 3 * 5,
                          20 + i % 2 * 5, 70 + i % 2, 30 + i % 3);
            player.line(line);
            player.run(1000);
        }
        std::printf("changing load: %.1f%% of the screen for each frame\n",
                    100.0 * player.painted / (10 * 62.5) / (ScreenSize * ScreenSize));

        player.state.leaving = true;
        uint32_t ms          = 0;
        for (; !player.ui->closed() && ms < 1000; ms += 16) player.run(16);
        check(ms < 400, "leaving takes " + std::to_string(ms) + " ms");
        int lit = 0;
        for (const auto pixel : player.display.pixels()) lit += pixel != 0;
        check(lit == 0, "black when closed");
    }

    check(preview::write_sheets(arguments[1], "monitor", shots, 5, 2), "write the sheet");
    std::printf("%s\n", failures ? "Some checks failed." : "All checks passed.");
    return failures != 0;
}
