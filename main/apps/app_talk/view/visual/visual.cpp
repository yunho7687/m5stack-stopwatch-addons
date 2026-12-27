/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "visual.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace talk {
namespace {

using theme::Color;

constexpr float FullTurn = 2.0f * std::numbers::pi_v<float>;

using theme::RingRadius;
constexpr float RingDelayMs  = 16.0f;    // Changes of state flood outwards.
constexpr float VoiceDelayMs = 38.0f;    // The voice travels outwards, from ring to ring.
constexpr float OrbitMs      = 5000.0f;  // One turn of the two hands-free heads.
constexpr int Heads          = 2;
constexpr float TailMs       = OrbitMs / Heads;
constexpr float HeadRise     = 0.10f;  // The part of a tail in front of the next head, where that head fades in.
constexpr uint32_t TrackMs   = 20;     // One step of the recorded level. The record must cover TailMs.

// The knock of the button, as the speed given to a spring that rests at 0.
constexpr float KnockOpen    = 42.0f;
constexpr float KnockClose   = -20.0f;
constexpr float KnockBlocked = -26.0f;

// How far a press gathers the rings: all of them towards the icon, and closer to each other.
constexpr float GatherIn    = 0.06f;
constexpr float GatherClose = 0.38f;
// No dot ever touches another one. The voice throws a dot into the gap before the next ring by no more than the first
// part, and it is never larger than the second part of the gap, or the third of its place in the ring.
constexpr float ThrowPart = 0.30f;
constexpr float PullPart  = 0.12f;  // The same, inwards.
constexpr float GapPart   = 0.52f;
constexpr float RowPart   = 0.66f;

constexpr Look colored(Color color, Color accent, Look look)
{
    look.red         = color.r / 255.0f;
    look.green       = color.g / 255.0f;
    look.blue        = color.b / 255.0f;
    look.accentRed   = accent.r / 255.0f;
    look.accentGreen = accent.g / 255.0f;
    look.accentBlue  = accent.b / 255.0f;
    return look;
}

constexpr Look StartingLook =
    colored(theme::Idle, theme::Idle, {.glow = 0.42f, .size = 0.30f, .spread = 0.75f, .trail = 0.58f, .spin = 0.02f});
constexpr Look FailedLook = colored(Color::Lerp(theme::Idle, theme::Talk, 0.55f), theme::Idle,
                                    {.glow = 0.60f, .size = 0.28f, .spread = 0.62f, .spin = 0.002f});
constexpr Look AsleepLook =
    colored(Color::Lerp(theme::Off, theme::Idle, 0.75f), theme::Off,
            {.glow = 0.62f, .size = 0.28f, .spread = 0.62f, .breath = 0.34f, .spin = 0.004f, .flow = 0.13f});
// Muted: calm and without colour, but the voice throws the rings about. So everybody sees that the microphone works.
constexpr Look MutedLook = colored(theme::Muted, Color::FromHex(0xFFFFFF),
                                   {.glow   = 0.34f,
                                    .size   = 0.33f,
                                    .spread = 0.90f,
                                    .breath = 0.08f,
                                    .swirl  = 0.18f,
                                    .spin   = 0.016f,
                                    .flow   = 0.30f,
                                    .out    = 0.95f});
// The same, but no app on the computer listens.
constexpr Look QuietLook = colored(theme::Muted, theme::Muted,
                                   {.glow   = 0.26f,
                                    .size   = 0.29f,
                                    .spread = 0.62f,
                                    .breath = 0.05f,
                                    .swirl  = 0.08f,
                                    .spin   = 0.010f,
                                    .flow   = 0.20f,
                                    .out    = 0.50f});
// A press that started nothing: the figure pulls itself together for a moment.
constexpr Look BlockedLook =
    colored(theme::Warning, theme::Warning,
            {.vivid = 0.72f, .glow = 0.40f, .size = 0.30f, .spread = 0.62f, .spin = 0.006f, .flow = 0.12f});
constexpr Look TalkingLook   = colored(theme::Talk, theme::TalkWarm,
                                       {.vivid  = 0.72f,
                                        .glow   = 0.68f,
                                        .size   = 0.38f,
                                        .spread = 1.0f,
                                        .breath = 0.18f,
                                        .spin   = 0.03f,
                                        .flow   = 1.1f,
                                        .out    = 1.0f});
constexpr Look HandsFreeLook = colored(
    theme::HandsFree, theme::HandsFreeDeep,
    {.vivid = 0.55f, .glow = 0.42f, .size = 0.36f, .spread = 1.0f, .trail = 0.6f, .spin = -0.02f, .around = 1.0f});
constexpr Look TailLook =
    colored(theme::Talk, theme::Talk,
            {.vivid = 0.72f, .glow = 0.46f, .size = 0.31f, .spread = 1.0f, .spin = 0.02f, .flow = 0.5f});
constexpr Look LetGoLook = colored(theme::Warning, theme::Warning,
                                   {.vivid = 0.72f, .glow = 0.50f, .size = 0.32f, .spread = 0.80f, .spin = 0.002f});

const Look& look_for(const State& state)
{
    switch (state.mode) {
        case Mode::Starting:
            return StartingLook;
        case Mode::Failed:
            return FailedLook;
        case Mode::NotConnected:
            return AsleepLook;
        case Mode::Muted:
            return state.blocked ? BlockedLook : state.listening ? MutedLook : QuietLook;
        case Mode::Talking:
            return TalkingLook;
        case Mode::HandsFree:
            return HandsFreeLook;
        case Mode::Tail:
            return TailLook;
        case Mode::LetGo:
            return LetGoLook;
    }
    return MutedLook;
}

// std::lerp takes care of cases that do not occur here, and is slow.
float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

float follow(float dtMs, float timeMs)
{
    return 1.0f - std::exp(-dtMs / timeMs);
}

// The way from red to green leads through a muddy grey. Push such a mix back to a clear colour.
Color clear_color(float red, float green, float blue, float vivid)
{
    const float high  = std::max({red, green, blue});
    const float range = high - std::min({red, green, blue});
    const float boost = range > 0.02f && vivid > 0.0f ? std::max(1.0f, vivid * high / range) : 1.0f;
    const auto byte   = [&](float value) {
        return uint8_t(std::clamp(high - (high - value) * boost, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return {byte(red), byte(green), byte(blue)};
}

void advance(float& phase, float turns)
{
    phase += turns;
    phase -= std::floor(phase);
}

}  // namespace

Visual::Visual(const DotSprites& dots) : _dots(dots)
{
    static_assert(RingRadius.size() == Rings);
    static_assert(TrackSteps * TrackMs > TailMs);
    for (int i = 0; i < SineSteps; ++i) _sine[i] = std::sin(FullTurn * i / SineSteps);
    // Dark at first, but the rings are apart already.
    constexpr Look Dark{.spread = 0.6f};
    _springs.snapTo(std::bit_cast<std::array<float, LookFields>>(Dark));
    for (auto& ring : _rings) ring.look = Dark;

    auto* place = _places.data();
    for (const int slots : Slots) {
        for (int slot = 0; slot < slots; ++slot) {
            const float angle = FullTurn * slot / slots;
            *place++          = {std::cos(angle), std::sin(angle)};
        }
    }
}

void Visual::animateTo(const State& state)
{
    _springs.setTarget(std::bit_cast<std::array<float, LookFields>>(look_for(state)));
    _motion = state.mode == Mode::Talking ? &theme::PressSpring : &theme::StateSpring;

    const auto knock = [this](float speed) {
        if (_gather.visible()) return;  // The press moves the rings already.
        _kick.velocity = speed;
        _kick.active   = true;
    };
    if (state.mode != _mode) {
        if (state.mode == Mode::Talking || state.mode == Mode::HandsFree) knock(KnockOpen);
        const bool closed = _mode == Mode::HandsFree && state.mode == Mode::Muted;
        if (state.mode == Mode::Tail || closed) knock(KnockClose);
    } else if (state.blocked && !_blocked) {
        knock(KnockBlocked);
    }
    _mode    = state.mode;
    _blocked = state.blocked;
}

void Visual::update(const State& state, uint32_t dtMs)
{
    _springs.step(dtMs, *_motion);
    _kick.Step(dtMs, theme::PressSpring);
    _gather.update(state, dtMs);

    _rings[0]         = {std::bit_cast<Look>(_springs.values()), _kick.value, _gather.value()};
    const float flood = follow(dtMs, RingDelayMs);
    for (int ring = 1; ring < Rings; ++ring) {
        const auto from = std::bit_cast<std::array<float, RingFields>>(_rings[ring - 1]);
        auto to         = std::bit_cast<std::array<float, RingFields>>(_rings[ring]);
        for (std::size_t i = 0; i < to.size(); ++i) to[i] += (from[i] - to[i]) * flood;
        _rings[ring] = std::bit_cast<Ring>(to);
    }

    const float time = state.level > _level ? theme::LevelAttackMs : theme::LevelDecayMs;
    record(_level + (state.level - _level) * follow(dtMs, time), dtMs);

    const Look& look    = _rings[0].look;
    const float seconds = dtMs / 1000.0f;
    advance(_spin, look.spin * seconds);
    advance(_swirl, look.spin * 3.0f * seconds);
    advance(_lean, look.spin * 2.0f * seconds);
    advance(_flow, look.flow * seconds);
    advance(_orbit, dtMs / OrbitMs);
    advance(_petal, 0.21f * seconds);
}

void Visual::record(float level, uint32_t dtMs)
{
    const float before = _level;
    _level             = level;
    _since_step += dtMs;
    while (_since_step >= TrackMs) {
        _since_step -= TrackMs;
        _track_head         = (_track_head + TrackSteps - 1) % TrackSteps;
        _track[_track_head] = level + (before - level) * (float(_since_step) / dtMs);
    }
}

float Visual::levelBefore(float ms) const
{
    const auto step  = [this](int i) { return _track[(_track_head + i) % TrackSteps]; };
    const float past = ms - _since_step;
    if (past < 0.0f) return _level + (step(0) - _level) * (ms / _since_step);
    const float position = past / TrackMs;
    const int index      = std::min(int(position), TrackSteps - 2);
    return step(index) + (step(index + 1) - step(index)) * (position - index);
}

void Visual::draw(mcui::render::Canvas& canvas, const Frame& frame)
{
    const float cx   = theme::CenterX + frame.dx;
    const float lean = 0.022f * std::sin(_lean * FullTurn);
    const Pose& pose = frame.pose;
    const float lift = pose.lift;  // The same for all rings: none may lag behind the finger.
    const float slid = std::min(std::fabs(lift), 1.0f);

    std::array<float, Rings> radii;
    for (int ring = 0; ring < Rings; ++ring) {
        const auto& [look, kick, gather] = _rings[ring];
        const float still                = RingRadius[0] * (1.0f - GatherIn * gather) +
                            (RingRadius[ring] - RingRadius[0]) * look.spread * (1.0f - GatherClose * gather);
        radii[ring] = mix(still, theme::RingSlid[ring], slid);
    }
    // The rings swell a little less than the icon, and only as far as there is room.
    constexpr int Last = Rings - 1;
    const float spare  = (ThrowPart + GapPart / 2) * (radii[Last] - radii[Last - 1]);
    // The states with a line of detail are those with a small figure.
    const float small  = std::clamp((0.9f - _rings[Last].look.spread) / 0.28f, 0.0f, 1.0f);
    const float reach  = mix(mix(theme::FigureRadius, theme::SmallFigure, small), theme::VisualRadius,
                             std::clamp((slid - 0.5f) / 0.4f, 0.0f, 1.0f));
    const float most   = (reach - spare) / radii[Last];
    const float wide   = std::min(mix(1.0f, pose.width, 0.8f), most);
    const float high   = std::min(mix(1.0f, pose.height, 0.8f), most);
    const float anchor = std::clamp(2.0f * lift, -1.0f, 1.0f);

    int dot = 0;
    for (int ring = 0; ring < Rings; ++ring) {
        const int slots                  = Slots[ring];
        const auto& [look, kick, gather] = _rings[ring];
        const float radius               = radii[ring];
        // On the way to an end, the side towards the text and the edge stays where it is when the ring swells.
        const float middle = theme::VisualY - theme::RingTravel[ring] * lift + radius * (high - 1.0f) * anchor;
        const float cy     = theme::placeY(middle, frame.scale) + frame.dy;
        const float turn   = _spin + (0.5f / slots + lean) * ring;
        const float turn_x = std::cos(turn * FullTurn);
        const float turn_y = std::sin(turn * FullTurn);
        const float breath = look.breath * std::sin((_flow - 0.19f * ring) * FullTurn);
        // To the next ring, and to the one before: at the sides, and how much less towards the icon's end.
        const int next      = std::min(ring + 1, Last);
        const int before    = std::max(ring - 1, 0);
        const auto side_gap = [&](int inner) { return std::max(0.0f, radii[inner + 1] - radii[inner]); };
        const auto closer = [&](int inner) { return (theme::RingTravel[inner] - theme::RingTravel[inner + 1]) * lift; };
        const float gap_out    = side_gap(next - 1);
        const float gap_in     = side_gap(before);
        const float closer_out = closer(next - 1);
        const float closer_in  = closer(before);
        const float voice      = look.out * levelBefore(VoiceDelayMs * ring);
        const bool tails       = std::fabs(look.trail) + std::fabs(look.around) > 0.001f;

        for (int slot = 0; slot < slots; ++slot, ++dot) {
            const float angle = turn + float(slot) / slots;

            // Talking: petals wander around, so that the figure is not a plain circle.
            const float petal =
                0.72f + 0.16f * sine(3.0f * angle + _petal) + 0.12f * sine(5.0f * angle - 2.0f * _petal);

            // Hands-free: 0 at a head, 1 at the end of its tail. Dots keep the level that the head left there.
            float tail = 0.0f;
            float old  = 0.0f;
            if (tails) {
                float behind = Heads * (_orbit - angle) - 0.13f * ring;
                behind -= int(behind) - (behind < 0.0f);
                const float rise = std::max(0.0f, (behind - (1.0f - HeadRise)) / HeadRise);
                tail             = std::max(rise, 1.0f - behind / (1.0f - HeadRise));
                old              = rise > 0.0f ? _level : levelBefore(behind * TailMs);
            }

            const float energy = voice * petal + look.around * old * std::min(1.0f, 1.6f * tail) + 0.8f * kick;
            const float light  = look.glow + breath + look.swirl * sine(2.0f * angle - 2.0f * _swirl + 0.16f * ring) +
                                look.trail * tail + 0.45f * energy;
            const float brightness = std::clamp(light, 0.0f, 1.0f);
            const float accent     = std::clamp(look.out * energy + look.around * (1.0f - tail), 0.0f, 1.0f);

            const auto& place = _places[dot];
            const float x     = place.x * turn_x - place.y * turn_y;
            const float y     = place.x * turn_y + place.y * turn_x;

            const float outside  = std::max(0.0f, gap_out + closer_out * y);
            const float inside   = std::max(0.0f, gap_in + closer_in * y);
            const float push     = std::clamp(0.36f * (energy + 0.3f * breath), -PullPart, ThrowPart);
            const float distance = radius + push * (push > 0.0f ? outside : inside);
            const float room     = radius * FullTurn / slots;
            const float largest =
                std::min({GapPart * outside, GapPart * inside, RowPart * room, DotSprites::MaxDiameter});
            const float diameter =
                std::max(std::min(room * (look.size * (0.7f + 0.5f * brightness) + 0.30f * energy), largest),
                         DotSprites::MinDiameter);
            const float reach_x = distance * wide * frame.scale;
            const float reach_y = distance * high * frame.scale;

            const Color color =
                clear_color(mix(look.red, look.accentRed, accent), mix(look.green, look.accentGreen, accent),
                            mix(look.blue, look.accentBlue, accent), look.vivid);
            _dots.draw(canvas, theme::ids::Visual + dot, cx + reach_x * x, cy + reach_y * y, diameter * frame.scale,
                       theme::faded(color, brightness * frame.opacity));
        }
    }
}

}  // namespace talk
