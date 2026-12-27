/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "rim.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <utility>

using namespace mcui::render;

namespace talk {
namespace {

constexpr float Pi = std::numbers::pi_v<float>;

constexpr float RiseMs      = 80.0f;  // Out of the edge, and back.
constexpr float SinkMs      = 60.0f;
constexpr float LevelUpMs   = 55.0f;
constexpr float LevelDownMs = 330.0f;
constexpr int DepthSteps    = 8;  // Of one pixel.

constexpr RimLook colored(theme::Color color, theme::Color crest, RimLook look)
{
    look.red        = color.r / 255.0f;
    look.green      = color.g / 255.0f;
    look.blue       = color.b / 255.0f;
    look.crestRed   = crest.r / 255.0f;
    look.crestGreen = crest.g / 255.0f;
    look.crestBlue  = crest.b / 255.0f;
    return look;
}

constexpr RimLook ListeningLook =
    colored(theme::HandsFree, theme::HandsFreeDeep,
            {.light = 0.74f, .depth = 9.0f, .wave = 4.0f, .voiceLight = 0.26f, .voiceDepth = 8.0f, .breath = 0.22f});
constexpr RimLook TalkingLook =
    colored(theme::Talk, theme::TalkWarm,
            {.light = 0.90f, .depth = 12.0f, .wave = 5.0f, .voiceLight = 0.10f, .voiceDepth = 8.0f, .breath = 0.12f});

float follow(float dtMs, float timeMs)
{
    return 1.0f - std::exp(-dtMs / timeMs);
}

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

void advance(float& phase, float turns)
{
    phase += turns;
    phase -= std::floor(phase);
}

}  // namespace

Rim::Rim()
{
    for (std::size_t i = 0; i < _sine.size(); ++i) _sine[i] = std::sin(2.0f * Pi * i / _sine.size());
    // Solid at the edge, then a glow that ends without a border.
    for (std::size_t i = 0; i < _falloff.size(); ++i) {
        const float part = std::clamp((i / 255.0f - 0.22f) / 0.78f, 0.0f, 1.0f);
        _falloff[i]      = std::lround(255.0f * std::pow(1.0f - part, 2.1f));
    }

    _pixels.reserve(7800);
    for (int y = 0; y < Half; ++y) {
        const float down = Half - y - 0.5f;
        Row row{uint16_t(_pixels.size()), 0, 0};
        for (int x = 0; x < Half; ++x) {
            const float across = Half - x - 0.5f;
            const float depth  = Half - std::hypot(across, down);
            if (depth < 0.0f) continue;
            if (depth >= MaxDepth) break;
            if (row.count == 0) row.left = x;
            ++row.count;
            const float angle = std::atan2(across, down) / (Pi / 2.0f) * Quarter;
            _pixels.push_back({uint8_t(depth * DepthSteps), uint8_t(std::min(int(angle), Quarter - 1))});
        }
        _rows[y] = row;
    }
}

void Rim::update(const State& state, bool slides, float opacity, uint32_t dtMs)
{
    const bool talks = state.mode == Mode::Talking || state.mode == Mode::Tail;
    const bool open  = (talks || state.mode == Mode::HandsFree) && !state.leaving;
    const bool dark  = _look.light < 0.004f;

    // In the dark it keeps its colours, so it goes as what it was and comes as what it will be.
    RimLook target = _look;
    if (open) {
        target = talks ? TalkingLook : ListeningLook;
        if (dark) {
            _look       = target;
            _look.light = _look.depth = 0.0f;
        }
    } else {
        target.light = target.depth = target.voiceLight = target.voiceDepth = target.wave = 0.0f;
    }
    for (auto& part : _parts) part.changed = 0;
    if (dark && !open) {
        for (auto& part : _parts) part.changed = std::exchange(part.depth, 0);
        return;
    }

    using Values       = std::array<float, sizeof(RimLook) / sizeof(float)>;
    auto values        = std::bit_cast<Values>(_look);
    const auto to      = std::bit_cast<Values>(target);
    const float settle = follow(dtMs, open ? RiseMs : SinkMs);
    for (std::size_t i = 0; i < values.size(); ++i) values[i] += (to[i] - values[i]) * settle;
    _look = std::bit_cast<RimLook>(values);
    // How far it still has to go.
    const float way = std::fabs(target.light - _look.light) + std::fabs(target.red - _look.red);

    _level += (state.level - _level) * follow(dtMs, state.level > _level ? LevelUpMs : LevelDownMs);
    const float seconds = dtMs / 1000.0f;
    advance(_wave_a, (0.10f + 0.10f * _level) * seconds);
    advance(_wave_b, (0.14f + 0.08f * _level) * seconds);
    advance(_breath, 0.32f * seconds);

    // It moves slowly enough to be painted in turns. That leaves the time for the figure, which follows the finger.
    // When it goes, there is less to paint in every frame, so all of it can go together.
    const bool quick   = way > (open ? 0.4f : 0.02f) || opacity != _opacity;
    const bool settled = way < 0.02f;
    const int count    = quick ? Parts : std::max(1, (settled && slides ? 1 : 2) / (state.slow ? 2 : 1));
    _opacity           = opacity;
    // Neighbours are not lit together, so that a quick change does not show as broad steps.
    static constexpr std::array<uint8_t, Parts> Order{0, 2, 1, 3};
    const Part& first = _parts[Order[_next]];
    for (int i = 0; i < count; ++i) {
        Part& part       = _parts[Order[_next]];
        const int before = part.depth;
        if (i == 0) {
            light(part, opacity);
        } else {
            part.angles = first.angles;
            part.depth  = first.depth;
        }
        part.changed = std::max(before, part.depth);
        _next        = (_next + 1) % Parts;
    }
}

void Rim::light(Part& part, float opacity) const
{
    const auto sine     = [this](float turns) { return _sine[int(turns * 256.0f + 1024.0f) & 255]; };
    const float breath  = 1.0f - _look.breath * (0.5f + 0.5f * sine(_breath));
    const float shine   = (_look.light + _look.voiceLight * _level) * breath;
    const float reach   = _look.depth + _look.voiceDepth * _level;
    const float wave_px = _look.wave * (0.6f + 0.8f * _level);
    float deepest       = 0.0f;
    for (int i = 0; i < Angles; ++i) {
        const float turn = float(i) / Angles;
        // Two sets of waves that run against each other never repeat.
        const float wave  = 0.5f + 0.28f * sine(3.0f * turn - _wave_a) + 0.22f * sine(5.0f * turn + _wave_b);
        const float depth = std::clamp(reach + wave_px * (wave - 0.5f), 0.5f, float(MaxDepth));
        const float crest = std::clamp(1.5f * (wave - 0.35f), 0.0f, 1.0f);
        const float shown = 247.0f * std::clamp(shine * (0.85f + 0.15f * wave), 0.0f, 1.0f) * opacity;
        const auto byte   = [&](float base, float top) { return uint32_t(mix(base, top, crest) * shown + 0.5f); };
        part.angles[i]    = {byte(_look.red, _look.crestRed) << 16 | byte(_look.blue, _look.crestBlue),
                             uint16_t(256.0f * 256.0f / (depth * DepthSteps)),
                             uint16_t(byte(_look.green, _look.crestGreen))};
        deepest           = std::max(deepest, depth);
    }
    part.depth = int(std::ceil(deepest));
}

template <bool Swapped>
void Rim::drawRows(const Surface& target, Point origin, const Rect& area) const
{
    // Spreads what 5 and 6 bits cannot show over neighbouring pixels. A dark glow would otherwise have borders.
    static constexpr uint8_t Pattern[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

    for (int y = area.y; y < area.Bottom(); ++y) {
        const Part& part = _parts[y / Band % Parts];
        if (part.depth == 0) continue;
        const bool upper       = y < Half;
        const Row& row         = _rows[upper ? y : 2 * Half - 1 - y];
        const Pixel* pixels    = _pixels.data() + row.first;
        const Angle* angles    = part.angles.data();
        auto* line             = reinterpret_cast<uint16_t*>(target.RowBytes(y - origin.y)) - origin.x;
        const uint8_t* pattern = Pattern[y & 3];
        const int deepest      = std::min(part.depth * DepthSteps, 255);

        const uint8_t* falloff = _falloff.data();
        const auto paint       = [=](int x, Pixel pixel, const Angle& angle) __attribute__((always_inline)) {
            const Angle look    = angle;
            const uint32_t part = pixel.depth * look.steepness >> 8;
            if (part >= 255) return;
            const uint32_t light    = falloff[part];
            const uint32_t noise    = pattern[x & 3];
            const uint32_t red_blue = look.redBlue * light + noise * (128 << 16 | 128);  // No carry: 247 is the most.
            const uint32_t green    = (look.green * light + noise * 64) >> 10;
            const uint32_t mixed    = red_blue >> 27 << 11 | green << 5 | (red_blue & 0xFFFF) >> 11;
            line[x]                 = Swapped ? uint16_t(mixed << 8 | mixed >> 8) : uint16_t(mixed);
        };
        // Clockwise from the top: which way the angles run in this quarter.
        const Angle* const from_left  = angles + (upper ? Angles - 1 : 2 * Quarter);
        const Angle* const from_right = angles + (upper ? 0 : 2 * Quarter - 1);

        const int left_end = std::min<int>(row.left + row.count, area.Right());
        for (int x = std::max<int>(row.left, area.x); x < left_end; ++x) {
            const Pixel pixel = pixels[x - row.left];
            if (pixel.depth > deepest) break;
            paint(x, pixel, from_left[upper ? -int(pixel.angle) : int(pixel.angle)]);
        }
        const int last       = 2 * Half - 1 - row.left;
        const int right_from = std::max<int>(last + 1 - row.count, area.x);
        for (int x = std::min<int>(last, area.Right() - 1); x >= right_from; --x) {
            const Pixel pixel = pixels[last - x];
            if (pixel.depth > deepest) break;
            paint(x, pixel, from_right[upper ? int(pixel.angle) : -int(pixel.angle)]);
        }
    }
}

void Rim::draw(const Surface& target, Point origin, const Rect& area) const
{
    if (target.format == PixelFormat::kRgb565Swapped) {
        drawRows<true>(target, origin, area);
    } else {
        drawRows<false>(target, origin, area);
    }
}

}  // namespace talk
