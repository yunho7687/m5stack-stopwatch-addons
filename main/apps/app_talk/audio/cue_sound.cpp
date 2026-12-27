/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "cue_sound.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace audio_cue {
namespace {

constexpr float Pi             = std::numbers::pi_v<float>;
constexpr float SecondHarmonic = 0.18f;
constexpr float ThirdHarmonic  = 0.05f;
constexpr float ReleaseMs      = 25.0f;  // Every sound ends in exact silence.
constexpr float TakeOverMs     = 5.0f;

// From 0 to 1 without a corner at either end.
float ease(float part)
{
    return 0.5f - 0.5f * std::cos(Pi * std::clamp(part, 0.0f, 1.0f));
}

void add(std::vector<float>& mix, const Note& note, int sample_rate)
{
    const float step_ms = 1000.0f / sample_rate;
    float phase         = 0.0f;
    for (std::size_t i = std::size_t(note.at / step_ms); i < mix.size(); ++i) {
        const float ms    = i * step_ms - note.at;
        const float slide = note.glide > 0 ? ease(ms / note.glide) : 1.0f;
        phase += 2 * Pi * (note.from_hz + (note.to_hz - note.from_hz) * slide) / sample_rate;
        if (phase > 2 * Pi) phase -= 2 * Pi;

        const float fade = std::exp(-std::max(0.0f, ms - note.attack) / note.decay);
        const float wave = std::sin(phase);
        // The harmonics, from the one sine. They die away sooner than the tone, as in a struck bar.
        const float second = 1.0f - 2.0f * wave * wave;
        const float third  = wave * (3.0f - 4.0f * wave * wave);
        const float tone   = wave + fade * (SecondHarmonic * second + fade * ThirdHarmonic * third);
        mix[i] += note.level * ease(ms / note.attack) * fade * tone;
    }
}

}  // namespace

std::vector<int16_t> render(const Sound& sound, int sample_rate)
{
    std::vector<float> mix(std::size_t(sound.length * sample_rate / 1000));
    for (const Note& note : sound.notes) {
        if (note.level > 0) add(mix, note, sample_rate);
    }
    const float release = ReleaseMs * sample_rate / 1000;
    float peak          = 0.0f;
    for (std::size_t i = 0; i < mix.size(); ++i) {
        mix[i] *= ease((mix.size() - 1 - i) / release);
        peak = std::max(peak, std::fabs(mix[i]));
    }
    std::vector<int16_t> samples(mix.size());
    const float scale = sound.peak * 32767.0f / peak;
    std::transform(mix.begin(), mix.end(), samples.begin(),
                   [scale](float value) { return int16_t(std::lround(value * scale)); });
    return samples;
}

Player::Player(const Pair& pair, int sample_rate)
    : _start(render(pair.start, sample_rate)),
      _end(render(pair.end, sample_rate)),
      _fade_samples(int(TakeOverMs * sample_rate / 1000))
{
}

void Player::play(Cue cue)
{
    if (playing()) {
        _fading    = _current;
        _fade_left = _fade_samples;
    }
    _current = {cue == Cue::Start ? &_start : &_end, 0};
}

bool Player::playing() const
{
    return _current.sound && _current.position < _current.sound->size();
}

int Player::take(Voice& voice)
{
    return voice.sound && voice.position < voice.sound->size() ? (*voice.sound)[voice.position++] : 0;
}

void Player::next(int16_t* samples, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i) {
        int value = take(_current);
        if (_fade_left > 0) value += take(_fading) * --_fade_left / _fade_samples;
        samples[i] = int16_t(std::clamp(value, -32768, 32767));
    }
}

}  // namespace audio_cue
