/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../model/mac_stats.h"
#include <cstdint>

namespace monitor {

enum class Mode : uint8_t {
    Starting,      // USB is being set up, or the program on the Mac may still be on its way.
    Failed,        // USB could not be set up. The only way on is to leave.
    NotConnected,  // No computer.
    Asleep,        // The Mac sleeps.
    Waiting,       // Connected, but the program on the Mac sends nothing.
    Live,
};

/**
 * @brief Everything the screen may know. AppMonitor fills it in on every frame.
 */
struct State {
    Mode mode    = Mode::Starting;
    bool leaving = false;  // The app is closing. It waits for MonitorUi::closed().
    model::MacStats stats;
    int brightness  = 100;  // The owner's brightness setting, 0..100.
    uint32_t now    = 0;    // Milliseconds.
    uint32_t idleMs = 0;    // Time since the last button press, touch or change of mode.
};

}  // namespace monitor
