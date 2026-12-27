/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "talk_session.h"

namespace model {

TalkSession::Output TalkSession::update(const Input& input)
{
    Output output{.end = _end_due, .pulse = _end_due && _end_pulse};
    _end_due = false;

    const Phase before = _phase;
    const bool was_on  = isOn();
    advance(input);
    const bool starts = _phase != before && (_phase == Phase::Talking || _phase == Phase::HandsFree);
    const bool closes = was_on && OpenMs > 0;  // The cue must wait until the microphone has closed.
    if (starts && !closes) {
        output = {.start = true, .align = !was_on, .pulse = true};
    } else if (_start_due && isOn()) {
        output = {.start = true, .pulse = true};
    }
    _start_due = starts && closes;
    if (output.start || _start_due) _start_time = input.now;
    if (was_on && !isOn()) {
        _end_due   = true;
        _end_pulse = before == Phase::HandsFree;
    }
    // Sliding back is felt at once. The end cue waits for the tail.
    if (input.event == TalkEvent::Undo && before == Phase::Talking && _phase == Phase::Tail) output.pulse = true;
    output.open = isOn() && input.now - _start_time >= OpenMs;
    return output;
}

void TalkSession::advance(const Input& input)
{
    const uint32_t now = input.now;
    if (!input.allowed) {
        _phase   = Phase::Off;
        _held    = false;
        _blocked = false;
        return;
    }

    const bool tap_starts = input.event == TalkEvent::Tap && (_phase == Phase::Off || _phase == Phase::Tail);
    const bool relistens =
        input.event == TalkEvent::Undo && _undo == Undo::Listen && (_phase == Phase::Off || _phase == Phase::Talking);
    handle(input.event, now);
    if (_held && now - _press_time >= LimitMs) {
        _held = false;
        if (_phase == Phase::Talking) _phase = Phase::LetGo;
    }

    if (!input.listening) {
        if (_phase != Phase::LetGo) _phase = Phase::Off;
        if (_held || tap_starts) {
            _blocked      = true;
            _blocked_time = now;
        } else if (now - _blocked_time >= BlockedMs) {
            _blocked = false;
        }
        return;
    }

    _blocked = false;
    if (_held) {
        _phase = Phase::Talking;
    } else if (tap_starts || relistens) {
        _phase = Phase::HandsFree;
    } else if (_phase == Phase::Tail && now - _end_time >= TailMs) {
        _phase = Phase::Off;
    }
}

// What ends or holds. A start also needs a computer that is reading the microphone.
void TalkSession::handle(TalkEvent event, uint32_t now)
{
    switch (event) {
        case TalkEvent::None:
            break;
        case TalkEvent::Tap:
            _undo = _phase == Phase::HandsFree ? Undo::Listen : Undo::Stop;
            if (_phase == Phase::HandsFree) _phase = Phase::Off;
            break;
        case TalkEvent::Hold:
            _undo       = _phase == Phase::HandsFree ? Undo::Listen : Undo::Stop;
            _held       = true;
            _press_time = now - TalkInput::HoldMs;
            break;
        case TalkEvent::Undo:
            if (_phase == Phase::HandsFree) _phase = Phase::Off;
            [[fallthrough]];
        case TalkEvent::HoldEnd:
            _held = false;
            if (_phase == Phase::Talking) {
                _phase    = Phase::Tail;
                _end_time = now;
            } else if (_phase == Phase::LetGo) {
                _phase = Phase::Off;
            }
            break;
        case TalkEvent::Cancel:
        case TalkEvent::Leave:
            _held  = false;
            _phase = Phase::Off;
            break;
    }
}

}  // namespace model
