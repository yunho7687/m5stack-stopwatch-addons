/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/core/animator.h>
#include <mooncake_ui/render/types.h>
#include <array>
#include <cstddef>
#include <cstdint>

/**
 * @brief Colours, motion, layout and budgets shared by the Talk components.
 */
namespace talk::theme {

using mcui::core::SpringConfig;
using mcui::render::Color;

/* -------------------------------- Colours --------------------------------- */
inline constexpr Color Background = Color::FromHex(0x000000);
inline constexpr Color Text       = Color::FromHex(0xE8ECF0);
inline constexpr Color Faint      = Color::FromHex(0x808890);
inline constexpr Color Off        = Color::FromHex(0x1C2430);
inline constexpr Color Idle       = Color::FromHex(0x5A6672);
// Muted. Neutral, because colours mean that the computer hears something.
inline constexpr Color Muted    = Color::FromHex(0xD6DCE2);
inline constexpr Color Talk     = Color::FromHex(0xFF4050);
inline constexpr Color TalkWarm = Color::FromHex(0xFF8A3C);
inline constexpr Color Warning  = Color::FromHex(0xFFB020);

// Listening. Far from red and from the neutral one, so that an open microphone is never missed.
inline constexpr Color HandsFree     = Color::FromHex(0x3AA0FF);
inline constexpr Color HandsFreeDeep = Color::FromHex(0x8A6CFF);

// The background is black, so fading a colour towards it equals opacity, and stays on the fast opaque path.
constexpr Color faded(Color color, float opacity)
{
    return Color::Lerp(Background, color, opacity);
}

/* --------------------------------- Motion --------------------------------- */
// Answer to the button, in step with the vibration. Settles in about 150 ms.
inline constexpr SpringConfig PressSpring{.stiffness = 900.0f, .damping = 52.0f, .rest_epsilon = 0.002f};
// Every other change of state. Settles in about 350 ms.
inline constexpr SpringConfig StateSpring{.stiffness = 260.0f, .damping = 30.0f, .rest_epsilon = 0.002f};
// Voice level: comes alive smoothly, and settles gently between words. Time constants of a one-pole filter.
inline constexpr float LevelAttackMs = 70.0f;
inline constexpr float LevelDecayMs  = 420.0f;
inline constexpr uint32_t PressMs    = 200;  // A press is undecided for this long: then it is a hold.
inline constexpr uint32_t OpenMs     = 350;
inline constexpr uint32_t LeaveMs    = 220;
inline constexpr uint32_t MaxStepMs  = 50;

/* --------------------------------- Layout --------------------------------- */
inline constexpr int ScreenSize   = 466;
inline constexpr int CenterX      = 233;
inline constexpr int VisualY      = 205;  // Centre of the figure at rest: the microphone icon with its rings.
inline constexpr int VisualRadius = 166;  // The rings stay inside this circle.
inline constexpr int TextTop      = 368;  // Texts lie below this, except the upper hint.
inline constexpr int TravelPx     = 80;   // The icon moves this far up or down with the finger.
inline constexpr int BackPx       = 30;   // Back from an end, this far takes back what it did.
inline constexpr int HeadingY     = 383;  // Vertical centres of the text lines.
inline constexpr int HeadingDrop  = 10;   // The heading makes this much room for the figure at the lower end.
inline constexpr int DetailY      = 382;  // Below a heading that has made room for it.

// The four rings of dots, from the icon outwards. The outer ones follow the icon less, so they come closer together
// where it goes. There is always room for a row of dots between them.
inline constexpr std::array<float, 4> RingRadius{70.0f, 91.0f, 112.0f, 133.0f};
inline constexpr std::array<float, 4> RingSlid{60.0f, 83.0f, 106.0f, 128.0f};  // With the icon at an end.
inline constexpr std::array<float, 4> RingTravel{80.0f, 66.5f, 53.0f, 40.0f};  // How far they move, in pixels.
static_assert(RingTravel[0] == TravelPx);

inline constexpr int FigureRadius = 158;    // In the middle it has texts above and below, also with a loud voice.
inline constexpr int SmallFigure  = 126;    // The same where a line of detail has moved the heading up.
inline constexpr float HintGone   = 0.64f;  // This far from the middle, a hint has left its place to the figure.

// How far the heading has moved down out of the way of the figure.
constexpr float headingDrop(float lift)
{
    const float down = (-lift - HintGone) / (1.0f - HintGone);
    return HeadingDrop * (down < 0.0f ? 0.0f : down > 1.0f ? 1.0f : down);
}
// The scale of a frame is about the centre of the screen.
constexpr float placeY(float y, float scale)
{
    constexpr float Middle = ScreenSize / 2.0f;
    return Middle + (y - Middle) * scale;
}

/* -------------------------------- Commands -------------------------------- */
namespace ids {
inline constexpr uint32_t Stage  = 1;
inline constexpr uint32_t Visual = 100;
inline constexpr uint32_t Hints  = 300;
inline constexpr uint32_t Status = 400;
}  // namespace ids
inline constexpr std::size_t StageCommands  = 1;
inline constexpr std::size_t VisualCommands = 136;
inline constexpr std::size_t HintsCommands  = 16;
inline constexpr std::size_t StatusCommands = 16;
inline constexpr std::size_t Commands       = StageCommands + VisualCommands + HintsCommands + StatusCommands;

}  // namespace talk::theme
