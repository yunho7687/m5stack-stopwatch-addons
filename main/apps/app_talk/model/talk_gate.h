/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstddef>
#include <cstdint>

namespace model {

/**
 * @brief Decides which microphone samples leave the watch, independent of audio and USB drivers.
 *
 * While open, samples pass unchanged and without delay, after a short fade at the start. As soon as it is closed,
 * nothing of what the microphone hears passes any more: the last sample that was sent sinks to zero within 5 ms, so
 * that there is no click, and then the output is exactly zero.
 */
class TalkGate {
public:
    static constexpr int SampleRate  = 48000;
    static constexpr int FadeSamples = SampleRate * 5 / 1000;

    void process(const int16_t* input, int16_t* output, std::size_t count, bool open);

    // Peak of what the microphone heard in the last block, sent or not, 0..32768. For the picture only.
    int peak() const
    {
        return _peak;
    }

private:
    int _gain  = 0;  // Of the microphone, 0..FadeSamples.
    int _sent  = 0;  // The last sample.
    int _last  = 0;  // The same, when the gate was closed,
    int _rest  = 0;  // and how much of it is left, 0..FadeSamples.
    bool _open = false;
    int _peak  = 0;
};

}  // namespace model
