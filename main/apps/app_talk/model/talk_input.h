/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <array>
#include <cstdint>

namespace model {

enum class TalkEvent : uint8_t {
    None,
    Tap,      // A button was released soon, or a finger slid down.
    Hold,     // A button has been down for HoldMs, or a finger slid up. It is still there.
    HoldEnd,  // It was released.
    Undo,     // The finger slid back: as it was before the last Tap or Hold.
    Cancel,   // Both buttons are down: no tap or hold comes from them.
    Leave,    // Both buttons were held.
};

/**
 * @brief Turns the two buttons into one stream of events; both work the same.
 *
 * The only place that tells a tap from a hold. It says nothing until that is decided. Every press becomes exactly one
 * of the two, unless the other button cancels it.
 *
 * What is down at the start or at a reset must be released before it counts.
 */
class TalkInput {
public:
    static constexpr uint32_t DebounceMs = 10;
    static constexpr uint32_t HoldMs     = 200;  // Released sooner is a tap.
    static constexpr uint32_t LeaveMs    = 500;

    // Call it every few milliseconds.
    TalkEvent update(uint32_t now, bool yellow, bool blue);
    // Forgets the current press, without an event.
    void reset();
    // Something is down that may still become a tap or a hold. For the picture only: nothing else may depend on it.
    bool pressing() const;
    // A button is down.
    bool active() const;

private:
    enum Source { Yellow, Blue, SourceCount, NoSource = SourceCount };

    struct Contact {
        bool raw         = false;
        bool down        = false;
        bool spent       = true;  // Must be released before it can count.
        uint32_t changed = 0;     // When raw changed last.
        uint32_t since   = 0;     // When it went down.

        void update(bool now_down, uint32_t now);
    };

    std::array<Contact, SourceCount> _contacts;
    Source _press       = NoSource;  // The press that counts now.
    bool _held          = false;     // It is a hold. Otherwise that is not decided yet.
    bool _both          = false;
    bool _left          = false;
    uint32_t _both_time = 0;

    TalkEvent updatePress(uint32_t now);
};

}  // namespace model
