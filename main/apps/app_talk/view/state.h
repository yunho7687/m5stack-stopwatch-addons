/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>

namespace talk {

enum class Mode : uint8_t {
    Starting,      // The USB microphone is being set up.
    Failed,        // It could not be set up. The only way on is to leave.
    NotConnected,  // No computer.
    Muted,         // The microphone works and moves the picture, but the computer gets silence.
    Talking,       // Push-to-talk, held. Begins when a press has become a hold.
    HandsFree,     // Shown as "Listening": from one tap to the next.
    Tail,          // Push-to-talk ends: the last 0.2 s are still being sent.
    LetGo,         // Held for too long: the microphone is off until the button is released.
};

/**
 * @brief The finger on the screen. For the picture only.
 */
struct Slide {
    bool hints   = false;  // It came or slid a short time ago.
    bool follows = false;  // It is there and moves the slider,
    float lift   = 0.0f;   // to here: 1 is the upper end, -1 the lower one.
};

/**
 * @brief Everything the screen may know. AppTalk fills it in on every frame; components only read it.
 */
struct State {
    Mode mode      = Mode::Starting;
    bool leaving   = false;  // The app is closing. It waits for Stage::closed().
    bool connected = false;  // USB is connected, so there is power.
    bool listening = false;  // An app on the computer is reading the microphone.
    bool blocked   = false;  // A press just started nothing: no app reads the microphone. Lasts a moment.
    bool pressing  = false;  // A button is pressed, and may still become a tap or a hold. For the picture only.
    bool slow      = false;  // Drawing takes nearly as long as a frame lasts. Leave out what can wait.
    Slide slide;
    float level     = 0.0f;  // What the microphone hears, also while muted: 0..1, linear in decibels. Not smoothed.
    int battery     = 0;     // Percent.
    int brightness  = 100;   // The owner's brightness setting, 0..100.
    uint32_t now    = 0;     // Milliseconds.
    uint32_t idleMs = 0;     // Time since the last button press, touch or change of mode.
};

}  // namespace talk
