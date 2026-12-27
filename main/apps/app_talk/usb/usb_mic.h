/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../model/talk_session.h"
#include <cstdint>
#include <memory>

namespace usb {

/**
 * @brief Turns the USB port from the built-in serial port into a microphone named "StopWatch Mic", and back.
 *
 * Audio streams for as long as the computer asks for it. It is digital silence unless the owner is talking. Meanwhile
 * the microphone is only measured for the picture, so that everybody sees that it works.
 * The audio task reads the buttons and the touch screen and gives the cues itself, a light pulse and a short sound, so
 * drawing on the screen can neither delay the start nor cut the end. Samples only pass through short RAM buffers.
 */
class UsbMic {
public:
    struct Status {
        bool connected = false;  // The computer has configured the microphone and the bus is active.
        bool listening = false;  // An app on the computer is reading the microphone.
        bool blocked   = false;  // A press just started nothing, because no app is reading the microphone.
        // For the picture only.
        bool pressing                   = false;  // A button is pressed, and may still become a tap or a hold.
        bool hints                      = false;  // A finger came to the screen or slid a short time ago.
        bool follows                    = false;  // It is there and moves the slider.
        float middle                    = 0.0f;   // The height where it has the slider in the middle, in pixels.
        model::TalkSession::Phase phase = model::TalkSession::Phase::Off;
    };

    UsbMic();
    ~UsbMic();

    // Takes the USB port. Returns false, with the serial port restored, if anything fails.
    bool start();
    // Gives the USB port back to serial and frees everything.
    void stop();

    Status status() const;
    // Lets a press open the microphone, for a moment. Call it on every loop: if the caller stalls, the
    // microphone closes by itself.
    void allowTalk();
    void forbidTalk();
    // Peak level of what the microphone heard since the last call, sent or not, 0..32768. For the picture only.
    int takeLevel();

private:
    struct Session;
    std::unique_ptr<Session> _session;
};

}  // namespace usb
