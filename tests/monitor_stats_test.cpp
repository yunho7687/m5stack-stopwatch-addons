/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// c++ -std=c++20 -Wall -Wextra tests/monitor_stats_test.cpp main/apps/app_monitor/model/mac_stats.cpp \
//     -o build/monitor_stats_test && build/monitor_stats_test
#undef NDEBUG
#include "../main/apps/app_monitor/model/mac_stats.h"
#include <cassert>
#include <cstdio>
#include <string>

using model::MacFeed;
using model::MacStats;
using model::parseMacStats;

int main()
{
    MacStats stats;
    assert(parseMacStats("M1 cpu=74 gpu=98 ct=97 gt=84 mem=24.8 max=36 w=73.5", stats));
    assert(stats.cpu == 74 && stats.gpu == 98 && stats.cpuTemp == 97 && stats.gpuTemp == 84);
    assert(stats.memoryUsed == 24.8f && stats.memoryTotal == 36 && stats.power == 73.5f);

    // Missing, unknown, broken and impossible values.
    assert(parseMacStats("M1 cpu=5 fan=1350 gpu= ct=nan gt=1e9 w=-3 mem=1.2.3 max\r", stats));
    assert(stats.cpu == 5 && std::isnan(stats.gpu) && std::isnan(stats.cpuTemp) && std::isnan(stats.gpuTemp));
    assert(std::isnan(stats.power) && std::isnan(stats.memoryUsed) && std::isnan(stats.memoryTotal));
    assert(parseMacStats("M1 cpu=101  gpu=7 ", stats) && std::isnan(stats.cpu) && stats.gpu == 7);
    assert(parseMacStats("M1", stats) && std::isnan(stats.gpu));

    // Something else leaves the values alone.
    assert(parseMacStats("M1 cpu=5", stats));
    for (const char* line : {"", "M", "M2 cpu=9", "M12 cpu=9", "hello", " M1 cpu=9"}) {
        assert(!parseMacStats(line, stats) && stats.cpu == 5);
    }

    // Lines arrive in pieces.
    MacFeed feed;
    assert(!feed.isFresh(0));
    feed.receive("=3 gpu=4\nM1 cp", 100);
    assert(!feed.isFresh(100));
    feed.receive("u=8\nM1 cpu=9", 200);
    assert(feed.isFresh(200) && feed.stats().cpu == 8);
    feed.receive("1\n", 300);
    assert(feed.stats().cpu == 91);
    assert(feed.isFresh(300 + MacFeed::FreshMs - 1) && !feed.isFresh(300 + MacFeed::FreshMs));

    // A line that is too long is dropped as a whole, and the next one counts.
    feed.receive("M1 cpu=1 " + std::string(500, 'x') + "\nM1 cpu=2\n", 5000);
    assert(feed.isFresh(5000) && feed.stats().cpu == 2);
    feed.receive("M1 cpu=3 " + std::string(500, 'x') + "\n", 20000);
    assert(!feed.isFresh(20000) && feed.stats().cpu == 2);

    // The clock may wrap.
    feed.receive("M1 cpu=1\n", 0xFFFFFF00);
    assert(feed.isFresh(0x10));
    feed.reset();
    assert(!feed.isFresh(0x10));
    std::puts("ok");
}
