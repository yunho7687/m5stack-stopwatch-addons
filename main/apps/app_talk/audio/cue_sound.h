/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace audio_cue {

// One struck or gliding tone. Times in milliseconds from the start of the sound.
struct Note {
    float at      = 0;
    float from_hz = 0;
    float to_hz   = 0;  // Reached at the end of glide.
    float glide   = 0;
    float level   = 0;  // 0..1, before the sound is scaled to its peak.
    float attack  = 0;
    float decay   = 0;  // Time constant.
};

struct Sound {
    float length = 0;
    float peak   = 0;  // Of full scale.
    std::array<Note, 3> notes;
};

struct Pair {
    const char* name;
    Sound start;
    Sound end;
};

/* ------------------------------- The sounds ------------------------------- */
// All of them are calculated here, from sine waves with a little second and third harmonic.

// Two soft mallet notes, a fourth up, and the same fourth down.
inline constexpr Pair Step{
    "step",
    {.length = 125,
     .peak   = 0.30f,
     .notes  = {{{.at = 0, .from_hz = 784, .to_hz = 784, .level = 0.8f, .attack = 5, .decay = 26},
                 {.at = 45, .from_hz = 1047, .to_hz = 1047, .level = 1.0f, .attack = 5, .decay = 26}}}},
    {.length = 260,
     .peak   = 0.26f,
     .notes  = {{{.at = 0, .from_hz = 1047, .to_hz = 1047, .level = 0.8f, .attack = 5, .decay = 32},
                 {.at = 70, .from_hz = 784, .to_hz = 784, .level = 1.0f, .attack = 6, .decay = 55}}}},
};

// One round tone that slides up a fifth, and slides back.
inline constexpr Pair Glide{
    "glide",
    {.length = 125,
     .peak   = 0.30f,
     .notes  = {{{.at = 0, .from_hz = 587, .to_hz = 880, .glide = 75, .level = 1.0f, .attack = 22, .decay = 60},
                 {.at = 0, .from_hz = 590, .to_hz = 884, .glide = 75, .level = 0.5f, .attack = 28, .decay = 50}}}},
    {.length = 260,
     .peak   = 0.26f,
     .notes  = {{{.at = 0, .from_hz = 880, .to_hz = 587, .glide = 120, .level = 1.0f, .attack = 18, .decay = 75},
                 {.at = 0, .from_hz = 884, .to_hz = 590, .glide = 120, .level = 0.5f, .attack = 24, .decay = 60}}}},
};

// A chord that opens from its lowest note, and closes back into it.
inline constexpr Pair Bloom{
    "bloom",
    {.length = 125,
     .peak   = 0.32f,
     .notes  = {{{.at = 0, .from_hz = 659, .to_hz = 659, .level = 1.0f, .attack = 8, .decay = 36},
                 {.at = 20, .from_hz = 988, .to_hz = 988, .level = 0.8f, .attack = 8, .decay = 32},
                 {.at = 40, .from_hz = 1319, .to_hz = 1319, .level = 0.7f, .attack = 8, .decay = 28}}}},
    {.length = 280,
     .peak   = 0.28f,
     .notes  = {{{.at = 0, .from_hz = 1319, .to_hz = 1319, .level = 0.5f, .attack = 8, .decay = 30},
                 {.at = 40, .from_hz = 988, .to_hz = 988, .level = 0.7f, .attack = 8, .decay = 40},
                 {.at = 80, .from_hz = 659, .to_hz = 659, .level = 1.0f, .attack = 9, .decay = 58}}}},
};

inline constexpr std::array<Pair, 3> Pairs{Step, Glide, Bloom};
// The pair in use. Change this line to swap the sounds.
inline constexpr const Pair& Chosen = Glide;

std::vector<int16_t> render(const Sound& sound, int sample_rate);

/**
 * @brief Plays the cues block by block, independent of audio drivers. A new cue takes over from one that is still
 * playing with a short fade, so nothing clicks.
 */
class Player {
public:
    enum class Cue { Start, End };

    Player(const Pair& pair, int sample_rate);

    void play(Cue cue);
    bool playing() const;
    // The next samples, silent when nothing is playing.
    void next(int16_t* samples, std::size_t count);

private:
    struct Voice {
        const std::vector<int16_t>* sound = nullptr;
        std::size_t position              = 0;
    };

    const std::vector<int16_t> _start;
    const std::vector<int16_t> _end;
    const int _fade_samples;
    Voice _current;
    Voice _fading;
    int _fade_left = 0;

    static int take(Voice& voice);
};

}  // namespace audio_cue
