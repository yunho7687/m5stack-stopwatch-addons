/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "monitor_ui.h"
#include <MonitorHeadingFont.h>
#include <MonitorNumberFont.h>
#include <MonitorTextFont.h>
#include <MonitorValueFont.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

using namespace mcui::render;
using mcui::core::SpringConfig;

namespace monitor {

namespace {

constexpr Color Background = Color::FromHex(0x000000);
constexpr Color Text       = Color::FromHex(0xE8ECF0);
constexpr Color Faint      = Color::FromHex(0x808890);
constexpr Color Cpu        = Color::FromHex(0x338CED);
constexpr Color CpuTrack   = Color::FromHex(0x0F2842);
constexpr Color Gpu        = Color::FromHex(0xE76624);
constexpr Color GpuTrack   = Color::FromHex(0x40200F);

constexpr int ScreenSize = 466;
constexpr int Center     = ScreenSize / 2;
constexpr int RingWidth  = 18;
constexpr int RingStart  = 1350;  // Tenths of a degree, clockwise from the right. The opening is at the bottom.
constexpr int RingSweep  = 2700;

// Vertical centres.
constexpr int LabelY     = 162;
constexpr int NumberY    = 222;
constexpr int LoadLabelY = 288;
constexpr int LoadY      = 315;
constexpr int PowerY     = 361;
constexpr int MemoryY    = 392;
constexpr int HeadingY   = 208;
constexpr int DetailY    = 254;
constexpr int Detail2Y   = 282;
constexpr int DotSize    = 12;
constexpr int DotGap     = 8;
constexpr int LoadX      = 60;  // From the middle to the centre of each load.
constexpr int PageMoves  = 8;   // Pixels until a page is invisible.

constexpr SpringConfig RingSpring{.stiffness = 60.0f, .damping = 15.5f, .rest_epsilon = 0.0005f};  // About 0.6 s.
constexpr SpringConfig PageSpring{.stiffness = 260.0f, .damping = 30.0f, .rest_epsilon = 0.002f};
constexpr SpringConfig LeaveSpring{.stiffness = 900.0f, .damping = 52.0f, .rest_epsilon = 0.002f};
constexpr float Black        = 0.01f;  // At this opacity every colour is black on the panel.
constexpr uint32_t MaxStepMs = 50;

struct Message {
    std::string_view heading;
    const char* detail  = "";
    const char* detail2 = "";
};

// The heading font holds only the characters used here: see MONITOR_HEADING in bake_montserrat.py. A drawing command
// holds 24 characters.
constexpr Message message_of(Mode mode)
{
    switch (mode) {
        case Mode::Starting:
            return {"Connecting"};
        case Mode::Failed:
            return {"USB failed", "Leave, then open", "Monitor again"};
        case Mode::NotConnected:
            return {"Not connected", "Plug into your Mac"};
        case Mode::Asleep:
            return {"Mac is asleep"};
        case Mode::Waiting:
            return {"No data yet", "On the STOPWATCH drive,", "open Start Monitor"};
        case Mode::Live:
            break;
    }
    return {""};
}

int width_of(std::string_view text, const BitmapFont& font)
{
    return font.MeasureText(text.data(), text.size()).width;
}

void draw_text(Canvas& canvas, uint32_t id, const char* text, const BitmapFont& font, Color color, int left, int middle)
{
    if (*text) canvas.Text(id, {int16_t(left), int16_t(middle - font.line_height / 2)}, text, font, color);
}

void draw_centered(Canvas& canvas, uint32_t id, const char* text, const BitmapFont& font, Color color, int x, int y)
{
    draw_text(canvas, id, text, font, color, x - width_of(text, font) / 2, y);
}

// Writes "-" for a value that the Mac could not read.
template <std::size_t Size>
void format(char (&text)[Size], float value, const char* unit)
{
    if (std::isnan(value)) {
        std::snprintf(text, Size, "-");
    } else {
        std::snprintf(text, Size, "%ld%s", std::lround(value), unit);
    }
}

float part_of(float percent)
{
    return std::isnan(percent) ? 0.0f : std::clamp(percent / 100.0f, 0.0f, 1.0f);
}

}  // namespace

struct MonitorUi::Ring {
    uint32_t id;  // And the next five.
    int radius;
    Color color;
    Color track;
};

MonitorUi::MonitorUi(IDisplayBackend& display, const std::array<Surface, 2>& strips)
    : _caps(display.Caps()),
      _list(_commands.data(), _commands.size(), _index.data(), _index.size()),
      _compositor(display, _rasterizer,
                  {.mode                    = RenderMode::kPartialStrip,
                   .primary_surface         = strips[0],
                   .secondary_surface       = strips[1],
                   .prev_cmd_storage        = _previous.data(),
                   .prev_cmd_capacity       = _previous.size(),
                   .clear_color             = Background,
                   .prev_cmd_index_slots    = _previous_index.data(),
                   .prev_cmd_index_capacity = _previous_index.size()})
{
    _compositor.InvalidateAll();
}

bool MonitorUi::closed() const
{
    return _state.leaving && _presence.value == 0.0f;
}

FrameStats MonitorUi::update(const State& state)
{
    const uint32_t dt = _started ? std::min(state.now - _state.now, MaxStepMs) : 0;
    _started          = true;
    _state            = state;
    const bool live   = state.mode == Mode::Live;
    if (live) _stats = state.stats;

    _cpu.SetTarget(live ? part_of(_stats.cpu) : 0.0f);
    _gpu.SetTarget(live ? part_of(_stats.gpu) : 0.0f);
    _cpu.Step(dt, RingSpring);
    _gpu.Step(dt, RingSpring);
    _page.show(state.mode);
    _page.update(dt, PageSpring);

    // Talk's rules: dim after a minute with a computer, and turn off on battery or while the Mac sleeps.
    _brightness.update({.leaving    = state.leaving,
                        .connected  = live || state.mode == Mode::Waiting,
                        .brightness = state.brightness,
                        .idleMs     = state.idleMs},
                       dt);

    _presence.SetTarget(state.leaving ? 0.0f : 1.0f);
    _presence.Step(dt, state.leaving ? LeaveSpring : PageSpring);
    if (state.leaving && (_presence.value < Black || brightness() == 0)) _presence.SnapTo(0.0f);

    // Nothing can be seen while the panel is off.
    if (brightness() == 0) return {.status = RenderStatus::kIdle};
    if (!state.leaving) _drift.update(dt);

    _dx      = _drift.offset().x;
    _dy      = _drift.offset().y;
    _page_dy = _dy + std::lround(_page.place() * PageMoves);
    _opacity = _page.opacity() * std::min(_presence.value, 1.0f);

    _list.Clear();
    Canvas canvas(_list, {0, 0, _caps.width, _caps.height});
    drawRing(canvas, {1, 212, Cpu, CpuTrack}, _cpu.value);
    drawRing(canvas, {7, 182, Gpu, GpuTrack}, _gpu.value);
    if (_opacity > 0.0f) {
        if (_page.shown() == Mode::Live) {
            drawStats(canvas);
        } else {
            drawMessage(canvas, _page.shown());
        }
    }
    return _compositor.RenderFrame(_list);
}

void MonitorUi::drawRing(Canvas& canvas, const Ring& ring, float part) const
{
    const float presence = std::min(_presence.value, 1.0f);
    const int x          = Center + _dx;
    const int y          = Center + _dy;
    const auto cap       = [&](uint32_t id, int angle, Color color) {
        const float radians = angle * std::numbers::pi_v<float> / 1800.0f;
        const float left    = x + ring.radius * std::cos(radians) - RingWidth / 2.0f;
        const float top     = y + ring.radius * std::sin(radians) - RingWidth / 2.0f;
        canvas.RoundRect(id, {int16_t(std::lround(left)), int16_t(std::lround(top)), RingWidth, RingWidth},
                               RingWidth / 2, color);
    };
    const auto draw = [&](uint32_t id, int sweep, Color color) {
        color = Color::Lerp(Background, color, presence);
        if (sweep > 0) {
            canvas.Arc(id, {int16_t(x), int16_t(y)}, ring.radius, RingWidth, RingStart, RingStart + sweep, color);
        }
        cap(id + 1, RingStart, color);
        cap(id + 2, RingStart + sweep, color);
    };
    draw(ring.id, RingSweep, ring.track);
    if (part > 0.0f) draw(ring.id + 3, std::lround(RingSweep * std::min(part, 1.0f)), ring.color);
}

void MonitorUi::drawStats(Canvas& canvas) const
{
    const auto shade = [this](Color color) { return Color::Lerp(Background, color, _opacity); };
    const int x      = Center + _dx;
    char text[32];

    // Without the temperature of the processor, the middle shows its load.
    const bool has_temperature = !std::isnan(_stats.cpuTemp);
    draw_centered(canvas, 20, has_temperature ? "CPU temp" : "CPU", MonitorTextFont, shade(Faint), x,
                  LabelY + _page_dy);
    format(text, has_temperature ? _stats.cpuTemp : _stats.cpu, "");
    const int width = width_of(text, MonitorNumberFont);
    // The sign stands beside the number, which stays in the middle.
    draw_text(canvas, 21, text, MonitorNumberFont, shade(Text), x - width / 2, NumberY + _page_dy);
    draw_text(canvas, 22, has_temperature ? "\u00B0" : "%", MonitorHeadingFont, shade(Faint), x + width / 2 + 4,
              NumberY - 24 + _page_dy);

    const auto draw_load = [&](uint32_t id, int middle, const char* name, float value, Color color) {
        const int left = middle - (DotSize + DotGap + width_of(name, MonitorTextFont)) / 2;
        const int y    = LoadLabelY + _page_dy;
        canvas.RoundRect(id, {int16_t(left), int16_t(y - DotSize / 2), DotSize, DotSize}, DotSize / 2, shade(color));
        draw_text(canvas, id + 1, name, MonitorTextFont, shade(Faint), left + DotSize + DotGap, y);
        format(text, value, "%");
        draw_centered(canvas, id + 2, text, MonitorValueFont, shade(Text), middle, LoadY + _page_dy);
    };
    draw_load(23, x - LoadX, "CPU", _stats.cpu, Cpu);
    draw_load(26, x + LoadX, "GPU", _stats.gpu, Gpu);

    if (!std::isnan(_stats.power)) {
        format(text, _stats.power, " W");
        draw_centered(canvas, 29, text, MonitorValueFont, shade(Text), x, PowerY + _page_dy);
    }
    if (!std::isnan(_stats.memoryUsed) && !std::isnan(_stats.memoryTotal)) {
        std::snprintf(text, sizeof(text), "%ld of %ld GB", std::lround(_stats.memoryUsed),
                      std::lround(_stats.memoryTotal));
        draw_centered(canvas, 30, text, MonitorTextFont, shade(Faint), x, MemoryY + _page_dy);
    }
}

void MonitorUi::drawMessage(Canvas& canvas, Mode mode) const
{
    const auto shade    = [this](Color color) { return Color::Lerp(Background, color, _opacity); };
    const auto& message = message_of(mode);
    const int x         = Center + _dx;
    draw_centered(canvas, 33, message.heading.data(), MonitorHeadingFont, shade(Text), x, HeadingY + _page_dy);
    draw_centered(canvas, 34, message.detail, MonitorTextFont, shade(Faint), x, DetailY + _page_dy);
    draw_centered(canvas, 35, message.detail2, MonitorTextFont, shade(Faint), x, Detail2Y + _page_dy);
}

}  // namespace monitor
