/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "status.h"
#include <TalkDetailFont.h>
#include <TalkHeadingFont.h>
#include <algorithm>
#include <cmath>

using namespace mcui::render;

namespace talk {

namespace {

// The fonts hold only the characters used here: see TALK_HEADING and TALK_DETAIL in bake_montserrat.py.
struct Look {
    std::string_view heading;
    std::string_view detail  = "";
    std::string_view detail2 = "";
    Color icon;
    Color text  = theme::Text;
    bool strike = false;
    bool waves  = false;
};

constexpr Look Starting{.heading = "Starting", .icon = theme::Idle};
constexpr Look Failed{.heading = "Mic failed",
                      .detail  = "Hold both buttons",
                      .detail2 = "and open it again",
                      .icon    = theme::Warning,
                      .text    = theme::Warning,
                      .strike  = true};
constexpr Look NotConnected{.heading = "Not connected", .detail = "Plug into a computer", .icon = theme::Idle};
constexpr Look Muted{.heading = "Muted", .icon = theme::Muted, .strike = true};
constexpr Look Unused{.heading = "Muted", .detail = "No app is recording", .icon = theme::Faint, .strike = true};
constexpr Look Blocked{.heading = "Not started",
                       .detail  = "No app is recording",
                       .icon    = theme::Warning,
                       .text    = theme::Warning,
                       .strike  = true};
// No detail: the finger is down, and letting go is the only thing to do.
constexpr Look Talking{.heading = "Talking", .icon = theme::Talk, .text = theme::Talk};
constexpr Look HandsFree{.heading = "Listening", .icon = theme::HandsFree, .text = theme::HandsFree, .waves = true};
constexpr Look LetGo{.heading = "Mic is off",
                     .detail  = "Let go, then try again",
                     .icon    = theme::Warning,
                     .text    = theme::Warning,
                     .strike  = true};

const Look& look_of(const State& state)
{
    switch (state.mode) {
        case Mode::Starting:
            return Starting;
        case Mode::Failed:
            return Failed;
        case Mode::NotConnected:
            return NotConnected;
        case Mode::Muted:
            if (state.blocked) return Blocked;
            return state.listening ? Muted : Unused;
        case Mode::Talking:
        case Mode::Tail:
            return Talking;
        case Mode::HandsFree:
            return HandsFree;
        case Mode::LetGo:
            return LetGo;
    }
    return Starting;
}

// While the last sound is sent, the text only begins to leave. Muted completes it, or a new press brings it back.
constexpr float TailLean = 0.4f;

// How far a text moves until it is invisible, in pixels.
constexpr int HeadingTravel = 10;
constexpr int DetailTravel  = 7;
constexpr int Detail2Travel = 4;
// With a detail line, the heading moves up by this much. The second line is this far below the first.
constexpr int HeadingRise = 34;
constexpr int Detail2Drop = 25;
constexpr int SecondRise  = 9;  // With two of them, everything moves up by this much more.

constexpr float GatherDip = 0.09f;  // Of the icon, under a press that may become a tap or a hold.
// The microphone, in pixels. (0, 0) is the middle of its height. All lines are equally wide, and the cup runs around
// the lower end of the capsule with the same distance everywhere.
struct Drawing {
    float line;  // Half the width of the lines.
    float capsule_top, capsule_radius;
    float cup_y, cup_radius;
    float foot_y, foot;  // Half the length of the foot.
    float wave_radius;   // The waves have the same centre as the cup.
    int strike;          // The line runs from (-strike, -strike) to (strike, strike).
    int gap;             // Width of the dark line below it, which cuts the microphone.
};
constexpr Drawing Icon{2.2f, -21.5f, 12.5f, -4.0f, 21.0f, 31.8f, 10.0f, 31.4f, 25, 12};
constexpr float Fine = 1.5f;  // The pictures have this many pixels for one on the screen, to stay sharp when scaled.
constexpr float LineFade   = 0.15f;  // A line fades in over the first part of its length, so no dot pops up.
constexpr float WaveAngle  = 0.58f;  // Half the length of a wave, in radians.
constexpr float WaveX      = Icon.wave_radius - 2.6f;  // The middle of its picture.
constexpr float StrikeFull = 0.995f;                   // From here on, the line is part of the picture.

// Distance from a point to the line segment a-b.
float distance_to_segment(float x, float y, PointF a, PointF b)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float t  = std::clamp(((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(x - a.x - t * dx, y - a.y - t * dy);
}

// Distance to the outline of the microphone, negative inside.
float distance_to_microphone(float x, float y)
{
    const float below   = y - Icon.cup_y;
    const float capsule = distance_to_segment(x, y, {0.0f, Icon.capsule_top}, {0.0f, Icon.cup_y}) - Icon.capsule_radius;
    const float cup     = below > 0.0f ? std::fabs(std::hypot(x, below) - Icon.cup_radius)
                                       : std::hypot(std::fabs(x) - Icon.cup_radius, below);
    const float stem    = distance_to_segment(x, y, {0.0f, Icon.cup_y + Icon.cup_radius}, {0.0f, Icon.foot_y});
    const float foot    = distance_to_segment(x, y, {-Icon.foot, Icon.foot_y}, {Icon.foot, Icon.foot_y});
    return std::min(capsule, std::min({cup, stem, foot}) - Icon.line);
}

// Distance to the middle of the line through the microphone.
float distance_to_strike(float x, float y)
{
    constexpr float Reach = Icon.strike;
    return distance_to_segment(x, y, {-Reach, -Reach}, {Reach, Reach});
}

// Distance to the outline of the right sound wave. (0, 0) is the centre of the cup.
float distance_to_wave(float x, float y)
{
    y                    = std::fabs(y);
    const float end_x    = Icon.wave_radius * std::cos(WaveAngle);
    const float end_y    = Icon.wave_radius * std::sin(WaveAngle);
    const bool beside    = y * end_x <= x * end_y;
    const float distance = beside ? std::fabs(std::hypot(x, y) - Icon.wave_radius) : std::hypot(x - end_x, y - end_y);
    return distance - Icon.line;
}

// Distance to what two shapes have in common, with its corners rounded.
float distance_to_both(float a, float b)
{
    constexpr float Round = 0.8f * Icon.line;
    return std::min(std::max(a, b), -Round) + std::hypot(std::max(a + Round, 0.0f), std::max(b + Round, 0.0f));
}

// How much of a pixel is inside an outline at this distance.
float coverage(float distance)
{
    return std::clamp(0.5f - distance, 0.0f, 1.0f);
}

// Where the icon is and how large.
struct Shape {
    float x, y;
    float width, height;
};

// Draws a picture of width x height. Its middle is at (x, y) from the centre of the icon.
void draw_mask(Canvas& canvas, uint32_t id, const uint8_t* mask, int width, int height, const Shape& shape, float x,
               float y, Color color)
{
    canvas.AlphaMaskTransform(id, SurfaceView::FromAlpha8(mask, width, height, width),
                              {.a  = shape.width / Fine,
                               .d  = shape.height / Fine,
                               .tx = shape.x + shape.width * (x - width / Fine / 2),
                               .ty = shape.y + shape.height * (y - height / Fine / 2)},
                              color);
}

// Uses id, and id + 1 for a long text: a command holds only 24 characters.
void draw_text(Canvas& canvas, uint32_t id, std::string_view text, const BitmapFont& font, Color color, int x, int y)
{
    constexpr std::size_t PartLength = 24;

    const auto size = font.MeasureText(text.data(), text.size());
    x -= size.width / 2;
    y -= size.height / 2;
    while (!text.empty()) {
        const auto length = text.size() > PartLength ? text.rfind(' ', PartLength - 1) + 1 : text.size();
        char part[PartLength + 1]{};
        text.copy(part, length);
        canvas.Text(id++, {int16_t(x), int16_t(y)}, part, font, color);
        x += font.MeasureText(part, length).width;
        text.remove_prefix(length);
    }
}

}  // namespace

/* --------------------------------- Colour --------------------------------- */
void Status::EasedColor::setTarget(theme::Color color)
{
    _channels[0].SetTarget(color.r / 255.0f);
    _channels[1].SetTarget(color.g / 255.0f);
    _channels[2].SetTarget(color.b / 255.0f);
}

void Status::EasedColor::update(uint32_t dtMs, const theme::SpringConfig& spring)
{
    for (auto& channel : _channels) channel.Step(dtMs, spring);
}

theme::Color Status::EasedColor::value() const
{
    const auto byte = [](float value) { return uint8_t(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return {byte(_channels[0].value), byte(_channels[1].value), byte(_channels[2].value)};
}

/* --------------------------------- Status --------------------------------- */
Status::Status() : _icon(IconWidth * IconHeight), _struck_icon(IconWidth * IconHeight)
{
    // Calls draw with every pixel and its place from the middle of the picture.
    const auto each_pixel = [](int width, int height, auto draw) {
        for (int i = 0; i < width * height; ++i) {
            draw(i, (i % width + 0.5f - width / 2) / Fine, (i / width + 0.5f - height / 2) / Fine);
        }
    };
    const auto alpha = [](float part) { return uint8_t(part * 255.0f + 0.5f); };

    each_pixel(IconWidth, IconHeight, [&](int i, float x, float y) {
        const float icon   = distance_to_microphone(x, y);
        const float strike = distance_to_strike(x, y);
        const float rest   = distance_to_both(icon, Icon.gap / 2.0f - strike);
        _icon[i]           = alpha(coverage(icon));
        _struck_icon[i]    = alpha(coverage(std::min(rest, strike - Icon.line)));
    });
    each_pixel(WaveWidth, WaveHeight, [&](int i, float x, float y) {
        _right_wave[i]                                      = alpha(coverage(distance_to_wave(x + WaveX, y)));
        _left_wave[i + WaveWidth - 1 - 2 * (i % WaveWidth)] = _right_wave[i];
    });
}

void Status::animateTo(const State& state)
{
    // The microphone closes as the app leaves. The picture fades as it is, without announcing that.
    if (state.leaving) return;

    const bool open     = state.mode == Mode::Talking || state.mode == Mode::HandsFree;
    const bool was_open = _mode == Mode::Talking || _mode == Mode::HandsFree;
    const bool push     = (open && !was_open) || (state.blocked && !_blocked) || state.mode == Mode::LetGo;
    _mode               = state.mode;
    _blocked            = state.blocked;

    _spring = push ? theme::PressSpring : theme::StateSpring;
    _heading.lean(state.mode == Mode::Tail ? TailLean : 0.0f);
    _detail.lean(state.mode == Mode::Tail ? TailLean : 0.0f);
    // The tail keeps the look of what it ends.
    if (state.mode == Mode::Tail) return;

    const Look& look = look_of(state);
    const bool more  = !look.detail.empty();
    const int rise   = look.detail2.empty() ? 0 : SecondRise;
    _heading.show({look.heading, look.text, theme::HeadingY - (more ? HeadingRise : 0) - rise});
    _detail.show({look.detail, theme::Faint, theme::DetailY - rise});
    _detail2.show({look.detail2, theme::Faint, theme::DetailY + Detail2Drop - rise});
    _icon_color.setTarget(look.icon);
    _strike.SetTarget(look.strike ? 1.0f : 0.0f);
    _waves.SetTarget(look.waves ? 1.0f : 0.0f);
}

void Status::update(const State& state, uint32_t dtMs)
{
    _heading.update(dtMs, _spring);
    _detail.update(dtMs, _spring);
    _detail2.update(dtMs, _spring);
    _icon_color.update(dtMs, _spring);
    _strike.Step(dtMs, theme::StateSpring);
    _waves.Step(dtMs, theme::StateSpring);
    _gather.update(state, dtMs);
}

void Status::draw(Canvas& canvas, const Frame& frame)
{
    drawIcon(canvas, frame);

    const int x          = theme::CenterX + std::lround(frame.dx);
    const int dy         = std::lround(frame.dy);
    const auto draw_line = [&](uint32_t id, const Swap<Line>& swap, const BitmapFont& font, int travel, int down) {
        const Line& line    = swap.shown();
        const float opacity = swap.opacity() * frame.opacity;
        if (opacity <= 0.0f) return;
        draw_text(canvas, id, line.text, font, theme::faded(line.color, opacity), x,
                  line.y + dy + down + std::lround(swap.place() * travel));
    };
    const int drop = std::lround(theme::headingDrop(frame.pose.lift));
    draw_line(theme::ids::Status + 5, _heading, TalkHeadingFont, HeadingTravel, drop);
    draw_line(theme::ids::Status + 6, _detail, TalkDetailFont, DetailTravel, 0);
    draw_line(theme::ids::Status + 8, _detail2, TalkDetailFont, Detail2Travel, 0);
}

void Status::drawIcon(Canvas& canvas, const Frame& frame) const
{
    const Pose& pose   = frame.pose;
    const float shrink = (1.0f - GatherDip * _gather.value()) * frame.scale;
    const Shape shape{
        .x      = theme::CenterX + frame.dx,
        .y      = theme::placeY(theme::VisualY - theme::TravelPx * pose.lift, frame.scale) + frame.dy,
        .width  = pose.width * shrink,
        .height = pose.height * shrink,
    };
    const Color color = theme::faded(_icon_color.value(), frame.opacity);

    const bool struck = _strike.value >= StrikeFull;
    draw_mask(canvas, theme::ids::Status, (struck ? _struck_icon : _icon).data(), IconWidth, IconHeight, shape, 0.0f,
              0.0f, color);

    if (_waves.value > 0.0f) {
        const Color wave = theme::faded(color, _waves.value / LineFade);
        // The waves grow from their middle.
        const float middle = shape.y + Icon.cup_y * shape.height;
        const int reach    = std::lround(WaveHeight / Fine / 2 * shape.height * std::min(_waves.value, 1.0f)) + 1;
        canvas.SetClip({0, int16_t(std::lround(middle) - reach), theme::ScreenSize, int16_t(2 * reach)});
        draw_mask(canvas, theme::ids::Status + 1, _right_wave.data(), WaveWidth, WaveHeight, shape, WaveX, Icon.cup_y,
                  wave);
        draw_mask(canvas, theme::ids::Status + 2, _left_wave.data(), WaveWidth, WaveHeight, shape, -WaveX, Icon.cup_y,
                  wave);
        canvas.ResetClip();
    }

    if (struck || _strike.value <= 0.0f) return;
    // Whole pixels along 45 degrees lie exactly on the line, so it grows without wobbling.
    const int x      = std::lround(shape.x);
    const int y      = std::lround(shape.y);
    const int reach  = std::lround(Icon.strike * std::min(shape.width, shape.height));
    const int length = std::lround(2 * reach * std::min(_strike.value, 1.0f));
    const Point from{int16_t(x - reach), int16_t(y - reach)};
    const Point to{int16_t(from.x + length), int16_t(from.y + length)};
    canvas.Line(theme::ids::Status + 3, from, to, Icon.gap, theme::Background);
    canvas.Line(theme::ids::Status + 4, from, to, std::lround(2 * Icon.line),
                theme::faded(color, _strike.value / LineFade));
}

}  // namespace talk
