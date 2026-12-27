/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "player.h"
#include "command_log.h"
#include "display.h"
#include "heap_watch.h"
#include <view/talk_ui.h>
#include <mooncake_ui/render/compositor.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>

using mcui::render::RenderStatus;

namespace preview {
namespace {

constexpr int ScreenSize        = talk::theme::ScreenSize;
constexpr int ShotSize          = 310;
constexpr uint32_t SteadyMs     = 500;    // Every change of state has settled by then.
constexpr float FullPushMs      = 11.0f;  // Measured on the watch for the full screen; in proportion for less.
constexpr float PieceMs         = 0.02f;  // To begin a new place on the panel. Estimated.
constexpr std::size_t ManySteps = 10;
constexpr uint32_t LeaveMs      = 1000;  // The app closes then in any case.
constexpr uint32_t CompareMs    = 1500;  // A state that lasted this long must look as if it had been reached directly.
constexpr int BurnInFrames      = 17;    // Not a round time, so that it does not fall in step with an animation.
constexpr int SparseRepaints    = 20;

// The fastest spring of the theme goes 18% of its way in one frame. A change that takes twice that is worth a look.
// What appears, vanishes or is replaced at once has about 100% (85% to 118% with different words in the same place);
// quick fades through two or three frames stay below 70%, and the large figure on its way a little above.
constexpr float LookLimit = 0.40f;
constexpr float PopLimit  = 0.75f;
// When the app has closed, nothing may be left to disappear at once.
constexpr float DarkLimit = 0.0005f;

double cpu_us()
{
    timespec time{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
    return time.tv_sec * 1e6 + time.tv_nsec / 1e3;
}

std::string format(const char* pattern, auto... values)
{
    char text[2000];
    std::snprintf(text, sizeof(text), pattern, values...);
    return text;
}

/**
 * @brief Chooses the frames for the contact sheet: dense around changes, sparse elsewhere.
 */
class ShotTimer {
public:
    explicit ShotTimer(const Scenario& scenario) : _scenario(scenario)
    {
    }

    bool wants(const Script& script, int brightness)
    {
        const uint32_t settled = script.settled_ms();
        const uint32_t now     = script.state().now;
        const bool many        = _scenario.steps.size() > ManySteps;
        // A state on its own also gets a short dense run while it is settled, to show how it moves.
        const bool moving  = _scenario.single() && now >= 1500 && now < 1800;
        const uint32_t gap = settled <= 100 && !many    ? 1
                             : settled <= 400 || moving ? 30
                             : _scenario.is_long() && now > 1000 && now < _scenario.sparse_until
                                 ? (_scenario.sparse_until - _scenario.sparse_from) / 12
                                 : 500;
        if (!script.step_begins() && now - _last < gap && std::abs(brightness - _brightness) < 10) return false;
        _last       = now;
        _brightness = brightness;
        return true;
    }

private:
    const Scenario& _scenario;
    uint32_t _last  = 0;
    int _brightness = 0;
};

Shot label(const Screen& screen, const Script& script, int brightness)
{
    const auto& state = script.state();
    std::string title = format("%u ms  %s", unsigned(state.now), mode_name(state.mode));
    std::string detail =
        format("%s%s%slevel %.2f  light %d%%", state.leaving ? "leaving  " : "", state.blocked ? "blocked  " : "",
               state.listening ? "" : "no app  ", state.level, brightness);
    // The panel is off without light, whatever was painted last.
    return make_shot(brightness > 0 ? screen : Screen(screen.size()), ShotSize, title, detail, script.step_begins());
}

Shot mark_region(Screen screen, const ChangeFinder::Worst& worst, const std::string& title, const std::string& detail)
{
    constexpr int Half       = 20;
    constexpr uint16_t Color = 0xFFE0;
    const int left = std::max(0, worst.x - Half), right = std::min(ScreenSize - 1, worst.x + Half);
    const int top = std::max(0, worst.y - Half), bottom = std::min(ScreenSize - 1, worst.y + Half);
    for (int x = left; x <= right; ++x) screen[top * ScreenSize + x] = screen[bottom * ScreenSize + x] = Color;
    for (int y = top; y <= bottom; ++y) screen[y * ScreenSize + left] = screen[y * ScreenSize + right] = Color;
    return make_shot(screen, ShotSize, title, detail);
}

// The last picture, drawn from scratch.
const Screen& repaint(talk::TalkUi& ui, Screen& pixels, bool rim)
{
    ui.redraw({pixels.data(), ScreenSize, ScreenSize, ScreenSize}, rim);
    return pixels;
}

// How the last state of the scenario looks when it is reached directly and lasts equally long.
Screen reach_directly(const Scenario& scenario, uint32_t settled_ms)
{
    Step step  = scenario.steps.back();
    step.at    = 0;
    step.alarm = false;
    const Scenario direct{scenario.name, {step}, settled_ms + 1, scenario.voice};
    Display display(ScreenSize);
    talk::TalkUi ui(display, display.strips());
    Script script(direct);
    while (script.next(false)) ui.update(script.state());
    Screen pixels(ScreenSize * ScreenSize);
    return repaint(ui, pixels, false);
}

void judge(Result& result, const CommandLog& log)
{
    const auto fail = [&](const char* pattern, auto... values) {
        result.failures.push_back(format(pattern, values...));
    };
    namespace theme = talk::theme;
    if (log.duplicates > 0) fail("%u commands dropped: id %u is used twice in a frame", log.duplicates, log.bad_id);
    if (log.overflows > 0) fail("%u commands dropped: the display list is full", log.overflows);
    if (log.cut_texts > 0) fail("%u texts cut to 24 bytes", log.cut_texts);
    const auto budget = [&](const char* name, int count, std::size_t limit) {
        if (count > int(limit)) fail("%s uses %d commands, its budget is %d", name, count, int(limit));
    };
    budget("stage", result.stage_commands, theme::StageCommands);
    budget("visual", result.visual_commands, theme::VisualCommands);
    budget("hints", result.hints_commands, theme::HintsCommands);
    budget("status", result.status_commands, theme::StatusCommands);
    if (result.region.change > LookLimit) {
        const auto text = format("%.0f%% of the region around (%d, %d) changes at once at %u ms",
                                 100 * result.region.change, result.region.x, result.region.y, result.region.ms);
        (result.region.change > PopLimit ? result.failures : result.remarks).push_back(text);
    }
    if (result.whole.change > LookLimit) {
        const auto text =
            format("%.0f%% of the whole picture changes at once at %u ms", 100 * result.whole.change, result.whole.ms);
        (result.whole.change > PopLimit ? result.failures : result.remarks).push_back(text);
    }
    if (result.outside.pixels > 0) {
        fail("%d lit pixels less than 4 px from the edge at %u ms", result.outside.pixels, result.outside.ms);
    }
    if (result.stale.pixels > 0) {
        fail("%d stale pixels: a full repaint differs at %u ms", result.stale.pixels, result.stale.ms);
    }
    if (result.text_difference > 0) {
        fail("%d pixels of the text area differ from reaching the last state directly", result.text_difference);
    }
    if (result.allocations > 0) {
        fail("%d heap allocations in TalkUi::update, the first one from\n%s", result.allocations,
             first_heap_allocation().c_str());
    }
}

}  // namespace

Result play(const Scenario& scenario, const std::filesystem::path& frames)
{
    Result result{.scenario = &scenario};
    Display display(ScreenSize);
    talk::TalkUi ui(display, display.strips());
    Script script(scenario);
    ShotTimer shot_timer(scenario);
    Screen fresh(ScreenSize * ScreenSize);
    BurnIn burn_in;
    ChangeFinder changes;
    ChangeFinder::Worst largest_dimming;
    uint32_t leave_time = 0;
    uint32_t burn_time  = 0;
    int brightness      = -1;
    int frame           = 0;
    bool dimming        = false;
    command_log         = {};
    reset_heap_watch();

    // Changes of the panel brightness are shown at 60 fps, wherever they happen.
    for (; script.next(dimming); ++frame) {
        const auto& state     = script.state();
        const uint32_t now    = state.now;
        const auto& screen    = display.pixels();
        const bool overdrawn  = script.step().alarm && script.step_begins();
        const int last_bright = brightness;
        if (overdrawn) {
            std::fill(display.pixels().begin(), display.pixels().end(), 0xFFFF);
            ui.invalidate();
        }

        display.clear_counts();
        mcui::render::FrameStats stats;
        {
            const HeapWatch watch;
            stats = ui.update(state);
        }
        brightness = ui.brightness();
        dimming    = last_bright >= 0 && brightness != last_bright;

        if (stats.status != RenderStatus::kOk && stats.status != RenderStatus::kIdle && result.failures.empty()) {
            result.failures.push_back(format("render status %d at %u ms", int(stats.status), now));
        }
        const auto* list = command_log.list;
        int stage = 0, visual = 0, hints = 0, status = 0;
        for (std::size_t i = 0; list != nullptr && i < list->Count(); ++i) {
            const uint32_t id = list->Data()[i].id;
            namespace ids     = talk::theme::ids;
            ++(id >= ids::Status ? status : id >= ids::Hints ? hints : id >= ids::Visual ? visual : stage);
        }
        result.stage_commands  = std::max(result.stage_commands, stage);
        result.visual_commands = std::max(result.visual_commands, visual);
        result.hints_commands  = std::max(result.hints_commands, hints);
        result.status_commands = std::max(result.status_commands, status);

        if (brightness > 0) {
            if (list != nullptr && (script.at_60fps() || frame % SparseRepaints == 0)) {
                result.stale.add(count_different(screen, repaint(ui, fresh, true)), now);
                // The light along the edge belongs there, everything else does not.
                result.outside.add(count_outside(repaint(ui, fresh, false)), now);
            }
        }
        if (script.at_60fps()) {
            result.costs.push_back({
                .commands = float(stage + visual + hints + status),
                .painted  = float(stats.dirty_pixels),
                .drawn    = float(stats.replayed_pixels),
                .push_ms  = FullPushMs * display.sent() / (ScreenSize * ScreenSize) + PieceMs * display.pieces(),
                .steady   = script.settled_ms() >= SteadyMs,
            });
            if (!frames.empty() &&
                !write_png(frames / format("%08u.png", now), ScreenSize, ScreenSize, screen.data())) {
                result.failures.push_back("cannot save " + frames.string());
                return result;
            }
        }
        // The voice may move the visual by half its size in one frame, as the attack in theme.h wants it. The silent
        // scenarios show whether the changes of state themselves are smooth.
        changes.add(screen, now, script.at_60fps(), state.level > 0);
        const float dimmed =
            script.at_60fps() && last_bright >= 0 ? std::abs(brightness - last_bright) / float(state.brightness) : 0;
        if (dimmed > largest_dimming.change) largest_dimming = {dimmed, now};
        if (now >= scenario.sparse_from && now < scenario.sparse_until && frame % BurnInFrames == 0) {
            if (burn_time > 0) burn_in.add(screen, brightness, now - burn_time);
            burn_time = now;
        }
        if (shot_timer.wants(script, brightness)) result.shots.push_back(label(screen, script, brightness));

        if (state.leaving && leave_time == 0) leave_time = now;
        if (ui.closed()) {
            result.leave_ms   = now - leave_time;
            const float light = brightness > 0 ? total_light(screen) : 0;
            if (light > DarkLimit) result.failures.push_back("the picture is not dark when the app closes");
            break;
        }
    }
    const auto& end = script.step();
    if (end.leaving && (result.leave_ms < 0 || result.leave_ms > int(LeaveMs))) {
        result.failures.push_back("the leaving animation does not end within 1 s");
    }
    result.last_screen = display.pixels();
    if (!scenario.single() && !end.leaving && script.settled_ms() >= CompareMs) {
        result.text_difference = compare_text(repaint(ui, fresh, false), reach_directly(scenario, script.settled_ms()));
    }
    changes.finish();
    result.region = changes.region();
    result.whole  = largest_dimming.change > changes.whole().change ? largest_dimming : changes.whole();
    result.voice  = changes.voice();
    if (result.region.change > 0) {
        const std::string detail = format("%.0f%% of the marked region", 100 * result.region.change);
        result.worst_shots.push_back(mark_region(changes.before(), result.region, scenario.name, "the frame before"));
        result.worst_shots.push_back(
            mark_region(changes.after(), result.region, format("%u ms", unsigned(result.region.ms)), detail));
    }
    result.allocations = heap_allocations();
    result.burn_in     = burn_in.report();
    judge(result, command_log);
    return result;
}

void time_frames(Result& result)
{
    Display display(ScreenSize);
    talk::TalkUi ui(display, display.strips());
    Script script(*result.scenario);
    for (std::size_t i = 0; script.next(false) && i < result.costs.size();) {
        const double start = cpu_us();
        ui.update(script.state());
        const double end = cpu_us();
        if (script.at_60fps()) result.costs[i++].cpu_us = end - start;
    }
}

}  // namespace preview
