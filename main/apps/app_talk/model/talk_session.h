/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "talk_input.h"
#include <cstdint>

namespace model {

/**
 * @brief Decides when the microphone is open: push-to-talk during a hold, or hands-free from one tap to the next.
 *
 * It learns of a press or a slide only when that is decided. Until then, everything stays as it was. An Undo goes back
 * to what was before the last tap or hold: to Listening without a gap, or to Off, as if that had been ended.
 *
 * Both begin with the start cue, which waits until the computer is reading the microphone. The microphone opens
 * together with it, so the computer hears it too; if the microphone is open already, it stays open. With OpenMs
 * above 0 it opens only that much later, and closes for that time if it was open. The end cue comes when nothing is
 * sent any more.
 */
class TalkSession {
public:
    static constexpr uint32_t OpenMs    = 0;  // From the start cue to the microphone. After 165 it cannot hear the cue.
    static constexpr uint32_t TailMs    = 200;            // Push-to-talk: keeps the end of the last word.
    static constexpr uint32_t LimitMs   = 3 * 60 * 1000;  // A stuck button must not leave the microphone open.
    static constexpr uint32_t BlockedMs = 2000;           // Long enough to read why nothing started.

    enum class Phase : uint8_t {
        Off,
        Talking,    // Push-to-talk, held.
        HandsFree,  // Open until the next tap.
        Tail,       // Push-to-talk is ending, but the microphone is still open.
        LetGo,      // Held for too long: off until released.
    };

    struct Input {
        uint32_t now    = 0;  // Milliseconds.
        TalkEvent event = TalkEvent::None;
        bool allowed    = false;  // False ends everything at once.
        bool listening  = false;  // The computer is reading the microphone.
    };
    struct Output {
        bool open  = false;  // Send the microphone; otherwise silence.
        bool start = false;  // Give the start cue now. The microphone opens OpenMs later.
        bool align = false;  // Realign the audio queue now. It holds nothing but silence.
        bool end   = false;  // Give the end cue now. The last call already closed the microphone.
        bool pulse = false;  // Vibrate now.
    };

    // Call it every few milliseconds.
    Output update(const Input& input);

    Phase phase() const
    {
        return _phase;
    }
    // A press just started nothing, because the computer is not reading the microphone.
    bool blocked() const
    {
        return _blocked;
    }

private:
    Phase _phase           = Phase::Off;
    bool _held             = false;
    bool _blocked          = false;
    bool _end_due          = false;  // The end cue comes with the next call, when the output is silent.
    bool _end_pulse        = false;
    bool _start_due        = false;  // The same for the start cue, if the microphone has to close for it.
    uint32_t _press_time   = 0;      // When the hold began.
    uint32_t _start_time   = 0;
    uint32_t _end_time     = 0;
    uint32_t _blocked_time = 0;

    enum class Undo : uint8_t { Stop, Listen };
    Undo _undo = Undo::Stop;  // What takes back the last tap or hold.

    void advance(const Input& input);
    void handle(TalkEvent event, uint32_t now);
    bool isOn() const
    {
        return _phase == Phase::Talking || _phase == Phase::HandsFree || _phase == Phase::Tail;
    }
};

}  // namespace model
