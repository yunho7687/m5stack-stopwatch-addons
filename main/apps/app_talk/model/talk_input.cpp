/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "talk_input.h"
#include <algorithm>

namespace model {

void TalkInput::Contact::update(bool now_down, uint32_t now)
{
    const bool was_down = down;
    if (now_down != raw) {
        raw     = now_down;
        changed = now;
    }
    if (now - changed >= DebounceMs) down = raw;
    if (!raw && !down) spent = false;
    if (down && !was_down) since = changed;
}

TalkEvent TalkInput::update(uint32_t now, bool yellow, bool blue)
{
    _contacts[Yellow].update(yellow, now);
    _contacts[Blue].update(blue, now);

    if (!_contacts[Yellow].down || !_contacts[Blue].down) {
        _both = false;
        return updatePress(now);
    }
    if (!_both) {
        _both      = true;
        _left      = false;
        _both_time = now;
        reset();
        return TalkEvent::Cancel;
    }
    if (_left || now - _both_time < LeaveMs) return TalkEvent::None;
    _left = true;
    return TalkEvent::Leave;
}

TalkEvent TalkInput::updatePress(uint32_t now)
{
    if (_press == NoSource) {
        for (int source = 0; source < SourceCount; ++source) {
            if (!_contacts[source].down || _contacts[source].spent) continue;
            _press = static_cast<Source>(source);
            _held  = false;
            break;
        }
        return TalkEvent::None;
    }

    const auto& contact = _contacts[_press];
    if (!contact.down) {
        _press = NoSource;
        return _held ? TalkEvent::HoldEnd : TalkEvent::Tap;
    }
    // The second button may have gone down just now, and cancels in a moment.
    const bool both = _contacts[Yellow].raw && _contacts[Blue].raw;
    if (_held || both || !contact.raw || now - contact.since < HoldMs) return TalkEvent::None;
    _held = true;
    return TalkEvent::Hold;
}

void TalkInput::reset()
{
    _press = NoSource;
    for (auto& contact : _contacts) contact.spent = true;
}

bool TalkInput::pressing() const
{
    return _press != NoSource && !_held;
}

bool TalkInput::active() const
{
    return std::ranges::any_of(_contacts, [](const Contact& contact) { return contact.down || contact.raw; });
}

}  // namespace model
