/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "mac_stats.h"
#include <cstdlib>

namespace model {

namespace {

struct Field {
    std::string_view name;
    float MacStats::* value;
    float most;
};

constexpr Field Fields[] = {
    {"cpu", &MacStats::cpu, 100},          {"gpu", &MacStats::gpu, 100},
    {"ct", &MacStats::cpuTemp, 150},       {"gt", &MacStats::gpuTemp, 150},
    {"mem", &MacStats::memoryUsed, 9999},  {"max", &MacStats::memoryTotal, 9999},
    {"w", &MacStats::power, 9999},
};

constexpr std::string_view Version = "M1";

// Digits with at most one point. Everything else that strtof() knows is not a value here.
bool parse_number(std::string_view text, float& value)
{
    char copy[12]{};
    if (text.empty() || text.size() >= sizeof(copy)) return false;
    if (text.find_first_not_of("0123456789.") != std::string_view::npos) return false;
    text.copy(copy, text.size());
    char* end;
    value = std::strtof(copy, &end);
    return end == copy + text.size();
}

}  // namespace

bool parseMacStats(std::string_view line, MacStats& stats)
{
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.substr(0, Version.size()) != Version) return false;
    line.remove_prefix(Version.size());
    if (!line.empty() && line.front() != ' ') return false;

    MacStats read;
    while (!line.empty()) {
        line.remove_prefix(1);  // The space.
        const auto word  = line.substr(0, line.find(' '));
        const auto equal = word.find('=');
        line.remove_prefix(word.size());
        if (equal == std::string_view::npos) continue;
        for (const auto& field : Fields) {
            float value;
            if (word.substr(0, equal) == field.name && parse_number(word.substr(equal + 1), value) &&
                value <= field.most) {
                read.*field.value = value;
            }
        }
    }
    stats = read;
    return true;
}

void MacFeed::receive(std::string_view bytes, uint32_t now)
{
    for (const char byte : bytes) {
        if (byte != '\n') {
            if (_length < _line.size()) {
                _line[_length++] = byte;
            } else {
                _too_long = true;
            }
            continue;
        }
        if (!_too_long && parseMacStats({_line.data(), _length}, _stats)) {
            _received = true;
            _time     = now;
        }
        _length   = 0;
        _too_long = false;
    }
}

void MacFeed::reset()
{
    *this = {};
}

}  // namespace model
