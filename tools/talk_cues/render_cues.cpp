/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// Writes the cue sounds of Talk as WAV files, with the code that plays them on the watch: start, a pause, end.
//
//   clang++ -std=c++20 -Wall -Wextra -Imain/apps/app_talk tools/talk_cues/render_cues.cpp \
//       main/apps/app_talk/audio/cue_sound.cpp -o /tmp/render_cues && /tmp/render_cues <folder>
#include <audio/cue_sound.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr int SampleRate = 48000;

bool write_wav(const std::string& path, const std::vector<int16_t>& samples)
{
    struct {
        char riff[4]         = {'R', 'I', 'F', 'F'};
        uint32_t size        = 0;
        char format[8]       = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
        uint32_t format_size = 16;
        uint16_t pcm = 1, channels = 1;
        uint32_t rate = SampleRate, bytes_per_second = SampleRate * 2;
        uint16_t bytes_per_sample = 2, bits = 16;
        char data[4]       = {'d', 'a', 't', 'a'};
        uint32_t data_size = 0;
    } header;
    static_assert(sizeof(header) == 44);
    header.data_size = samples.size() * 2;
    header.size      = header.data_size + 36;

    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool ok = std::fwrite(&header, sizeof(header), 1, file) == 1 &&
                    std::fwrite(samples.data(), 2, samples.size(), file) == samples.size();
    return std::fclose(file) == 0 && ok;
}

int peak(const std::vector<int16_t>& samples)
{
    int most = 0;
    for (const int sample : samples) most = std::max(most, std::abs(sample));
    return most;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: render_cues <folder>\n");
        return 2;
    }
    int number = 1;
    for (const auto& pair : audio_cue::Pairs) {
        const auto start = audio_cue::render(pair.start, SampleRate);
        const auto end   = audio_cue::render(pair.end, SampleRate);
        std::vector<int16_t> all(SampleRate / 5);
        all.insert(all.end(), start.begin(), start.end());
        all.resize(all.size() + SampleRate);
        all.insert(all.end(), end.begin(), end.end());
        all.resize(all.size() + SampleRate / 2);
        const std::string path = std::string(argv[1]) + "/cue_" + std::to_string(number++) + "_" + pair.name + ".wav";
        if (!write_wav(path, all)) {
            std::fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }
        std::printf("%s  start %zu ms, end %zu ms, peak %d and %d of 32767\n", path.c_str(),
                    start.size() * 1000 / SampleRate, end.size() * 1000 / SampleRate, peak(start), peak(end));
    }
}
