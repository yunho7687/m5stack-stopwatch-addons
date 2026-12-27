/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Plays the Talk screen through every state and change, saves pictures of it and checks it.
// Usage: talk_preview <output directory> [scenario]
// The exit code is 1 when a check fails.
#include "player.h"
#include <view/theme.h>
#include <pthread.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <numeric>
#include <string_view>
#include <thread>

using namespace preview;

namespace {

constexpr float PushLimitMs = 10.0f;

constexpr char ChecksIntro[] = R"(CHECKS
region, whole  largest change of a 32x32 region and of the whole picture between two frames that motion does not
               explain, and when. 100%: everything at once; from 40% look at it, from 70% it fails. While there
               is a voice, the visual is left out
voice          the same for the regions of the visual while there is a voice; not judged
edge           lit pixels less than 4 px from the edge of the round screen
stale          pixels that a full repaint draws differently
text           pixels of the text area that differ from reaching the last state directly
new            heap allocations in TalkUi::update
leave          time until the app may close

)";

constexpr char CostsIntro[] = R"(
COST PER FRAME: average, 95th percentile, maximum
painted        1000 pixels that are painted again
drawn          the same, but a pixel counts once for every command that touches it; average only
push           ms to send all changes to the panel, estimated at 11 ms for the full screen
steady         95th percentile of push from 0.5 s after a change of state
Mac            us for TalkUi::update on this computer, only to compare two versions. This is NOT a time of the watch.

)";

constexpr char BurnInIntro[] = R"(
BURN-IN over the long scenarios, with the brightness of the panel applied. The owner's setting is 60%.
light          average of the pixel that shines most and of the whole screen; 100% is always white at full brightness
always lit     share of the round screen that is never dark
panel          lowest brightness

)";

struct Spread {
    float average = 0, p95 = 0, most = 0;
};

Spread spread(const std::vector<Cost>& costs, float Cost::* member, bool steady_only = false)
{
    std::vector<float> values;
    for (const auto& cost : costs) {
        if (cost.steady || !steady_only) values.push_back(cost.*member);
    }
    if (values.empty()) return {};
    std::sort(values.begin(), values.end());
    return {std::accumulate(values.begin(), values.end(), 0.0f) / values.size(), values[(values.size() - 1) * 95 / 100],
            values.back()};
}

// Returns the number of scenarios that failed.
int print_checks(const std::vector<Result>& results)
{
    std::printf("%s", ChecksIntro);
    std::printf("%-28s %-6s %-18s %-18s %5s %5s %6s %5s %4s %6s\n", "scenario", "", "region, ms", "whole, ms", "voice",
                "edge", "stale", "text", "new", "leave");
    int failed = 0;
    for (const auto& result : results) {
        const auto optional = [](int value) { return value < 0 ? std::string("-") : std::to_string(value); };
        std::printf("%-28s %-6s %3.0f%% at %-10u %3.0f%% at %-10u %4.0f%% %5d %6d %5s %4d %6s\n",
                    result.scenario->name.c_str(),
                    !result.failures.empty()  ? "FAILED"
                    : !result.remarks.empty() ? "look"
                                              : "ok",
                    100 * result.region.change, result.region.ms, 100 * result.whole.change, result.whole.ms,
                    100 * result.voice.change, result.outside.pixels, result.stale.pixels,
                    optional(result.text_difference).c_str(), result.allocations, optional(result.leave_ms).c_str());
        failed += !result.failures.empty();
    }
    std::printf("\n");
    for (const auto& result : results) {
        for (const auto& failure : result.failures) {
            std::printf("FAILED %s: %s\n", result.scenario->name.c_str(), failure.c_str());
        }
        for (const auto& remark : result.remarks) {
            std::printf("look   %s: %s\n", result.scenario->name.c_str(), remark.c_str());
        }
    }
    int stage = 0, visual = 0, hints = 0, status = 0;
    for (const auto& result : results) {
        stage  = std::max(stage, result.stage_commands);
        visual = std::max(visual, result.visual_commands);
        hints  = std::max(hints, result.hints_commands);
        status = std::max(status, result.status_commands);
    }
    std::printf("%d of %zu scenarios failed. Most commands in a frame: stage %d, visual %d, hints %d, status %d.\n",
                failed, results.size(), stage, visual, hints, status);
    return failed;
}

void print_burn_in(const std::vector<Result>& results)
{
    std::printf("%s", BurnInIntro);
    std::printf("%-28s %-26s %-8s %-11s %s\n", "scenario", "light, brightest pixel", "screen", "always lit", "panel");
    for (const auto& result : results) {
        if (!result.scenario->is_long()) continue;
        const auto& report = result.burn_in;
        std::printf("%-28s %5.1f%% at (%3d, %3d)        %5.2f%%   %5.1f%%      %3d%%\n", result.scenario->name.c_str(),
                    100 * report.highest, report.x, report.y, 100 * report.average, 100 * report.always_lit,
                    report.brightness);
    }
}

void print_costs(const std::vector<Result>& results)
{
    std::printf("%s", CostsIntro);
    std::printf("%-28s %-13s %-19s %-7s %-16s %-7s %s\n", "scenario", "commands", "painted", "drawn", "push", "steady",
                "Mac");
    std::vector<const Result*> heavy;
    for (const auto& result : results) {
        const auto commands = spread(result.costs, &Cost::commands);
        const auto painted  = spread(result.costs, &Cost::painted);
        const auto drawn    = spread(result.costs, &Cost::drawn);
        const auto push     = spread(result.costs, &Cost::push_ms);
        const auto steady   = spread(result.costs, &Cost::push_ms, true);
        const auto cpu      = spread(result.costs, &Cost::cpu_us);
        const bool slow     = steady.p95 > PushLimitMs;
        if (slow) heavy.push_back(&result);
        char mac[40] = "    -     -     -";
        if (!result.scenario->is_long()) {
            std::snprintf(mac, sizeof(mac), "%5.0f %5.0f %5.0f", cpu.average, cpu.p95, cpu.most);
        }
        std::printf("%-28s %3.0f %3.0f %3.0f   %5.1f %5.1f %5.1f   %5.1f   %4.1f %4.1f %4.1f   %4.1f%s  %s\n",
                    result.scenario->name.c_str(), commands.average, commands.p95, commands.most,
                    painted.average / 1000, painted.p95 / 1000, painted.most / 1000, drawn.average / 1000, push.average,
                    push.p95, push.most, steady.p95, slow ? "!" : " ", mac);
    }
    std::printf("\nMore than %.0f ms for the push alone while steady (95th percentile, from 0.5 s after a change):",
                PushLimitMs);
    for (const auto* result : heavy) std::printf(" %s", result->scenario->name.c_str());
    std::printf("%s\n", heavy.empty() ? " none" : "");
}

bool write_overview(const std::filesystem::path& output, const std::vector<Result>& results)
{
    std::vector<Shot> shots;
    for (const auto& result : results) {
        if (result.scenario->single()) {
            shots.push_back(make_shot(result.last_screen, talk::theme::ScreenSize, result.scenario->name, ""));
        }
    }
    return write_sheets(output, "overview", shots, 4, 4);
}

}  // namespace

int main(int argc, char** argv)
{
    const auto start = std::chrono::steady_clock::now();
    std::vector<const Scenario*> chosen;
    for (const auto& scenario : scenarios()) {
        if (argc == 2 || (argc == 3 && scenario.name == argv[2])) chosen.push_back(&scenario);
    }
    if (chosen.empty()) {
        std::fprintf(stderr, "usage: %s <output directory> [scenario]\n\nscenarios:\n", argv[0]);
        for (const auto& scenario : scenarios()) std::fprintf(stderr, "  %s\n", scenario.name.c_str());
        return 2;
    }
    const std::filesystem::path output = argv[1];
    std::filesystem::create_directories(output);
    std::filesystem::path frames;
    if (argc == 3) {
        frames = output / chosen.front()->name;
        std::filesystem::create_directories(frames);
        for (const auto& old : std::filesystem::directory_iterator(frames)) {
            if (old.path().extension() == ".png") std::filesystem::remove(old.path());
        }
    }

    // The long ones first, so that nobody waits for them at the end.
    std::vector<std::size_t> order(chosen.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return chosen[a]->end > chosen[b]->end; });
    std::vector<Result> results(chosen.size());
    std::atomic_size_t next = 0;
    std::atomic_bool saved  = true;
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < std::min<std::size_t>(std::thread::hardware_concurrency(), chosen.size()); ++i) {
        threads.emplace_back([&] {
            pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0);
            for (std::size_t job; (job = next++) < order.size();) {
                auto& result = results[order[job]];
                result       = play(*chosen[order[job]], frames);
                if (!write_sheets(output, result.scenario->name, result.shots, 6, 5)) saved = false;
                result.shots.clear();
            }
        });
    }
    for (auto& thread : threads) thread.join();
    if (chosen.size() > 1) {
        std::vector<Shot> changes;
        for (auto& result : results) {
            std::move(result.worst_shots.begin(), result.worst_shots.end(), std::back_inserter(changes));
        }
        if (!write_overview(output, results) || !write_sheets(output, "largest-changes", changes, 6, 5)) saved = false;
    }
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    for (auto& result : results) {
        if (!result.scenario->is_long()) time_frames(result);
    }

    const int failed = print_checks(results);

    print_costs(results);
    if (std::any_of(chosen.begin(), chosen.end(), [](auto* scenario) { return scenario->is_long(); })) {
        print_burn_in(results);
    }
    if (!saved) std::fprintf(stderr, "cannot write to %s\n", output.c_str());
    const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - start;
    std::printf("\nPictures: %s   (%.1f s)\n", std::filesystem::absolute(output).c_str(), elapsed.count());
    return saved && failed == 0 ? 0 : 1;
}
