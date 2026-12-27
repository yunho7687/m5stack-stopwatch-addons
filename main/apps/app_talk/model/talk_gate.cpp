/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "talk_gate.h"
#include <algorithm>
#include <cstdlib>

namespace model {

void TalkGate::process(const int16_t* input, int16_t* output, std::size_t count, bool open)
{
    if (_open && !open) {
        _gain = 0;
        _last = _sent;
        _rest = FadeSamples;
    }
    _open = open;
    _peak = 0;
    for (std::size_t i = 0; i < count; ++i) {
        _peak    = std::max(_peak, std::abs(static_cast<int>(input[i])));
        _rest    = std::max(_rest - 1, 0);
        int sent = _last * _rest / FadeSamples;
        if (open) {
            _gain = std::min(_gain + 1, FadeSamples);
            sent  = std::clamp(sent + input[i] * _gain / FadeSamples, -32768, 32767);
        }
        output[i] = static_cast<int16_t>(sent);
        _sent     = sent;
    }
}

}  // namespace model
