/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// The watch without its hardware, for talk_control_test.cpp and talk_slide_test.cpp.
#pragma once
#include <apps/app_talk/model/talk_controls.h>
#include <apps/app_talk/model/talk_session.h>
#include <cstdio>
#include <cstdlib>

using model::TalkControls;
using model::TalkEvent;
using model::TalkInput;
using model::TalkSession;
using Phase = TalkSession::Phase;

#define CHECK(condition)                                                         \
    if (!(condition)) {                                                          \
        std::printf("%s: line %d failed: %s\n", __func__, __LINE__, #condition); \
        std::exit(1);                                                            \
    }

inline constexpr uint32_t StepMs = 5;  // As on the watch.
inline constexpr uint32_t OpenMs = TalkSession::OpenMs;
inline constexpr uint32_t HoldMs = TalkInput::HoldMs;
// These tests pass with and without a wait for the start cue.
inline constexpr bool OpensAtOnce = OpenMs == 0;

// The controls and the session together, as the audio task runs them.
struct Watch {
    TalkControls controls;
    TalkSession session;
    // Starts just before the millisecond counter wraps.
    TalkControls::Raw raw{.now = UINT32_MAX - 300};
    bool allowed       = true;
    bool listening     = true;
    bool open          = false;
    int starts         = 0;
    int aligns         = 0;
    int ends           = 0;
    int pulses         = 0;
    int leaves         = 0;
    int events         = 0;
    uint32_t opened_ms = 0;
    uint32_t step      = StepMs;
    bool talked        = false;  // It has been in push-to-talk.

    explicit Watch(bool settle = true)
    {
        if (settle) run(200);
    }
    void run(uint32_t ms)
    {
        for (uint32_t t = 0; t < ms; t += step) {
            raw.now += step;
            if (!allowed) controls.reset();
            const auto event  = controls.update(raw);
            const auto output = session.update({raw.now, event, allowed, listening});
            // The end cue never comes while the microphone is open, nor in the 5 ms in which it fades out.
            CHECK(!(output.end && (output.open || open)));
            // The start cue does only if nothing waits for it.
            CHECK(OpensAtOnce || !(output.start && (output.open || open)));
            CHECK(!(output.start && output.end) &&
                  (!output.pulse || output.start || output.end || event == TalkEvent::Undo));
            // Only silence may be dropped.
            CHECK(!output.align || (output.start && !open));
            aligns += output.align;
            starts += output.start;
            ends += output.end;
            pulses += output.pulse;
            open = output.open;
            leaves += event == TalkEvent::Leave;
            events += event != TalkEvent::None;
            opened_ms += open ? step : 0;
            talked |= session.phase() == Phase::Talking;
        }
    }
    void press(bool TalkControls::Raw::* source, uint32_t ms)
    {
        raw.*source = true;
        run(ms);
        raw.*source = false;
    }
    Phase phase() const
    {
        return session.phase();
    }
};
