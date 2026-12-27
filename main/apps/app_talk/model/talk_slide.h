/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "talk_input.h"
#include <array>
#include <cstdint>

namespace model {

/**
 * @brief Moves the slider with the finger, and tells when it reaches an end or leaves it again.
 *
 * The slider moves exactly as far as the finger, wherever that is on the screen. Hold comes at the upper end and Tap at
 * the lower one. As long as the finger stays, every one of them can be taken back: Undo comes when the slider has gone
 * back by BackPx. Letting go ends a hold with HoldEnd, and keeps what the lower end has switched.
 *
 * A finger may rest on the glass for as long as it likes, because that is how the watch is held. One that rests or only
 * drifts, by less than StepPx in StepMs, does nothing: the slider goes back to where it belongs. It belongs where the
 * finger was StepMs ago, not where it is now, so that a slide which has just begun loses nothing. A slide counts from
 * where it began, and the slider never goes back during one.
 *
 * A finger that is down at the start or at a reset must leave before it counts.
 */
class TalkSlide {
public:
    static constexpr float TravelPx     = 80.0f;  // From the middle to an end.
    static constexpr float BackPx       = 30.0f;  // From an end, to take back what it did.
    static constexpr float StepPx       = 25.0f;
    static constexpr uint32_t StepMs    = 800;
    static constexpr float HintPx       = 28.0f;  // A slide this long shows the hints again.
    static constexpr uint32_t HintMs    = 2000;
    static constexpr uint32_t ReleaseMs = 100;  // A light finger may lose contact for a moment.
    static_assert(StepPx < BackPx);             // Or a slow drift would add up.

    struct Raw {
        uint32_t now = 0;  // Milliseconds.
        bool touch   = false;
        int x        = 0;
        int y        = 0;
    };

    // The touch panel is square, and also reports a hand that holds the watch, in the corners outside the round glass.
    static bool isOnGlass(int x, int y);

    // Call it every few milliseconds. While it is not enabled, no slide begins; one that holds goes on.
    TalkEvent update(const Raw& raw, bool enabled);
    // Forgets the current touch, without an event.
    void reset();

    // The slider is at the upper end.
    bool holding() const
    {
        return _place == Place::Up;
    }

    /* For the picture only: nothing else may depend on these. */
    // The finger moves the slider.
    bool follows() const
    {
        return _follows;
    }
    // The height on the screen where the finger has the slider in the middle, in pixels.
    float middle() const
    {
        return _middle + _slack;
    }
    // The finger came or slid a short time ago.
    bool hints() const
    {
        return _hints;
    }

private:
    enum class Place : uint8_t { Middle, Up, Down };

    bool _started      = false;  // _now is valid.
    uint32_t _now      = 0;
    bool _down         = true;  // The finger is there. Short gaps do not count.
    bool _spent        = true;  // It must leave before it can count.
    uint32_t _seen     = 0;     // When the panel reported it last.
    uint32_t _came     = 0;     // When it came.
    int _x             = 0;     // Where it was then.
    int _y             = 0;
    Place _place       = Place::Middle;
    float _middle      = 0.0f;   // Height at which the finger has the slider in the middle.
    float _slack       = 0.0f;   // What the picture still has to give back after the slider was put in its place.
    bool _slides       = false;  // The finger has moved by StepPx in the last StepMs.
    bool _follows      = false;
    bool _hints        = false;
    uint32_t _hints_at = 0;

    // Where the finger was in the last StepMs, the oldest first.
    struct Trace {
        uint32_t ms;
        int y;
        int highest, lowest;  // From then until the next one.
    };
    static constexpr uint32_t TraceMs = 20;
    std::array<Trace, StepMs / TraceMs + 2> _trace{};
    int _traces = 0;

    TalkEvent follow(int x, int y, uint32_t dtMs, bool enabled);
    TalkEvent move(int y);
    TalkEvent lose();
    void begin(int y);
    void trace(int y);
    int yBefore(int y) const;
    int slideStart(int y) const;
    void settle(int y);
    void showHints();
};

}  // namespace model
