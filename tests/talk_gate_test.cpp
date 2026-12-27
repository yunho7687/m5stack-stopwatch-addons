/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Runs on the computer:
//   c++ -std=c++20 -Wall -Wextra -fsanitize=address,undefined tests/talk_gate_test.cpp
//       main/apps/app_talk/model/talk_gate.cpp -o /tmp/talk_gate_test && /tmp/talk_gate_test
#include "../main/apps/app_talk/model/talk_gate.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using model::TalkGate;

namespace {

constexpr int Block = 240;
constexpr int Fade  = TalkGate::FadeSamples;

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                              \
        }                                                              \
    } while (0)

// Feeds samples and presses the button in [press, release), both multiples of the block size.
std::vector<int16_t> run(TalkGate& gate, const std::vector<int16_t>& input, int press, int release)
{
    std::vector<int16_t> output(input.size());
    for (std::size_t at = 0; at < input.size(); at += Block) {
        const bool pressed = static_cast<int>(at) >= press && static_cast<int>(at) < release;
        gate.process(&input[at], &output[at], Block, pressed);
    }
    return output;
}

std::vector<int16_t> ramp(int count)
{
    std::vector<int16_t> samples(count);
    for (int i = 0; i < count; ++i) samples[i] = static_cast<int16_t>(i % 30000 + 1);  // Never zero.
    return samples;
}

bool allZero(const std::vector<int16_t>& samples, int from, int to)
{
    return std::all_of(samples.begin() + from, samples.begin() + to, [](int16_t s) { return s == 0; });
}

void silentWhenNotPressed()
{
    TalkGate gate;
    const std::vector<int16_t> loud(Block * 100, -32768);
    CHECK(allZero(run(gate, loud, -1, -1), 0, Block * 100));
    CHECK(gate.peak() == 32768);  // But the picture shows that the microphone works.
}

void sendsExactlyWhatWasHeld()
{
    TalkGate gate;
    const int press = Block * 40, release = Block * 100, total = Block * 160;
    const auto input  = ramp(total);
    const auto output = run(gate, input, press, release);

    CHECK(allZero(output, 0, press));
    for (int i = press + Fade; i < release; ++i) CHECK(output[i] == input[i]);  // Unchanged and not delayed.
    CHECK(allZero(output, release + Fade, total));
}

void fadesWithoutClicks()
{
    TalkGate gate;
    const auto output = run(gate, std::vector<int16_t>(Block * 160, 32767), Block * 40, Block * 100);
    const int step    = 32767 / Fade + 1;
    for (std::size_t i = 1; i < output.size(); ++i) CHECK(std::abs(output[i] - output[i - 1]) <= step);
}

// Whatever the microphone hears while muted, the computer gets the very same samples. So nothing of it can leak, also
// not around a switch, or when one follows another quickly.
void sendsNothingHeardWhileMuted()
{
    constexpr int Blocks = 20000;
    std::mt19937 random(1);
    std::uniform_int_distribution<int> sample(-32768, 32767);
    TalkGate quiet_gate, loud_gate;
    std::vector<int16_t> quiet(Block), loud(Block), quiet_output(Block), loud_output(Block);
    bool open       = false;
    int closed_for  = 0;
    int switches    = 0;
    int muted_total = 0;
    for (int block = 0; block < Blocks; ++block) {
        const bool before = open;
        if (random() % 5 == 0) open = !open;
        switches += open != before;
        closed_for = open ? 0 : closed_for + 1;
        for (int i = 0; i < Block; ++i) {
            loud[i]  = static_cast<int16_t>(sample(random));
            quiet[i] = open ? loud[i] : int16_t{0};
        }
        quiet_gate.process(quiet.data(), quiet_output.data(), Block, open);
        loud_gate.process(loud.data(), loud_output.data(), Block, open);
        CHECK(quiet_output == loud_output);
        if (!open) CHECK(loud_gate.peak() > 0);
        if (closed_for > 1) {
            CHECK(allZero(loud_output, 0, Block));
            ++muted_total;
        }
    }
    CHECK(switches > 1000 && muted_total > 1000);
}

void reportsPeak()
{
    TalkGate gate;
    std::vector<int16_t> block(Block, -32768);
    for (int i = 0; i < 40; ++i) gate.process(block.data(), std::vector<int16_t>(Block).data(), Block, true);
    CHECK(gate.peak() == 32768);
}

}  // namespace

int main()
{
    silentWhenNotPressed();
    sendsExactlyWhatWasHeld();
    fadesWithoutClicks();
    sendsNothingHeardWhileMuted();
    reportsPeak();
    std::puts("talk_gate: all tests passed");
}
