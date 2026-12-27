/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "state.h"

namespace talk {

/**
 * @brief Whether an app on the computer reads the microphone, without the short breaks: apps often close the
 * microphone and open it again at once, and the words on the screen must not flicker with that.
 */
class SteadyUse {
public:
    bool update(const State& state)
    {
        if (state.listening == _listening) _since = state.now;
        // Where the words change anyway, they say at once what is true now.
        const bool anew = !_started || state.mode != _mode || state.blocked != _blocked;
        if (anew || state.now - _since >= SteadyMs) {
            _listening = state.listening;
            _since     = state.now;
        }
        _started = true;
        _mode    = state.mode;
        _blocked = state.blocked;
        return _listening;
    }

private:
    static constexpr uint32_t SteadyMs = 500;

    uint32_t _since = 0;  // The last moment when nothing was different.
    Mode _mode      = Mode::Starting;
    bool _blocked   = false;
    bool _listening = false;
    bool _started   = false;
};

}  // namespace talk
