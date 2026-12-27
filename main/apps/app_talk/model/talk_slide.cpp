/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "talk_slide.h"
#include <algorithm>
#include <cmath>

namespace model {

namespace {

constexpr float SlackMs         = 90.0f;  // How fast the picture gives it back: a time constant.
constexpr int JumpPx            = 80;     // Between two reports. No finger is that fast, so it is another one.
constexpr int SamePlacePx       = 25;
constexpr uint32_t SameFingerMs = 400;  // A resting finger that comes back this soon is not a new one.
// Faster than any drift: this many pixels in so many traces, that is 0.1 s.
constexpr int ClearPx     = 5;
constexpr int ClearTraces = 5;

}  // namespace

bool TalkSlide::isOnGlass(int x, int y)
{
    constexpr int Center = 233;
    constexpr int Radius = 225;  // Leaves out the rim.
    const int dx         = x - Center;
    const int dy         = y - Center;
    return dx * dx + dy * dy <= Radius * Radius;
}

TalkEvent TalkSlide::update(const Raw& raw, bool enabled)
{
    if (!_started) _now = _seen = raw.now;
    _started          = true;
    const uint32_t dt = raw.now - _now;
    _now              = raw.now;
    if (_hints && _now - _hints_at >= HintMs) _hints = false;

    // A finger that has come over the glass may slide off it.
    if (raw.touch && (_down || isOnGlass(raw.x, raw.y))) return follow(raw.x, raw.y, dt, enabled);
    return lose();
}

TalkEvent TalkSlide::follow(int x, int y, uint32_t dtMs, bool enabled)
{
    if (!_down) {
        const bool same_place = std::abs(x - _x) <= SamePlacePx && std::abs(y - _y) <= SamePlacePx;
        const bool rested     = same_place && _now - _seen < SameFingerMs && _seen - _came >= HintMs;
        _down                 = true;
        _spent                = false;
        if (!rested) {
            _came = _now;
            showHints();
        }
        begin(y);
    } else if (std::abs(x - _x) > JumpPx || std::abs(y - _y) > JumpPx) {
        // Another finger takes over the slider where it is.
        _middle += y - _y;
        for (Trace& trace : _trace) {
            trace.y += y - _y;
            trace.highest += y - _y;
            trace.lowest += y - _y;
        }
    }
    _seen = _now;
    _x    = x;
    _y    = y;
    if (!enabled && !holding()) begin(y);
    _follows = !_spent && (enabled || holding());
    if (!_follows) return TalkEvent::None;

    _slack *= std::exp(-float(dtMs) / SlackMs);
    return move(y);
}

TalkEvent TalkSlide::move(int y)
{
    // The slider stops at its ends, and turns back together with the finger.
    _middle = std::clamp(_middle, y - TravelPx, y + TravelPx);

    trace(y);
    settle(y);

    const float up = _middle - y;
    if (_place != Place::Middle) {
        if (std::fabs(up) > TravelPx - BackPx) return TalkEvent::None;
        _place = Place::Middle;
        showHints();
        return TalkEvent::Undo;
    }
    if (std::fabs(up) >= HintPx) showHints();
    if (std::fabs(up) < TravelPx) return TalkEvent::None;
    _place = up > 0.0f ? Place::Up : Place::Down;
    _hints = false;
    return up > 0.0f ? TalkEvent::Hold : TalkEvent::Tap;
}

// The panel does not report the finger.
TalkEvent TalkSlide::lose()
{
    // During a hold, the picture waits too: a light finger may be back in a moment.
    _follows = _follows && holding();
    if (!_down || _now - _seen < ReleaseMs) return TalkEvent::None;
    const bool held = holding();
    _down           = false;
    _follows        = false;
    _place          = Place::Middle;
    return held ? TalkEvent::HoldEnd : TalkEvent::None;
}

void TalkSlide::reset()
{
    _down    = true;
    _spent   = true;
    _seen    = _now;
    _place   = Place::Middle;
    _follows = false;
    _hints   = false;
}

// The slider is in the middle, wherever the finger is.
void TalkSlide::begin(int y)
{
    _place  = Place::Middle;
    _middle = y;
    _slack  = 0.0f;
    _slides = false;
    _traces = 0;
    trace(y);
}

void TalkSlide::trace(int y)
{
    if (_traces > 0 && _now - _trace[_traces - 1].ms < TraceMs) {
        Trace& last  = _trace[_traces - 1];
        last.highest = std::min(last.highest, y);
        last.lowest  = std::max(last.lowest, y);
        return;
    }
    // Keeps one that is StepMs old.
    int old = 0;
    while (old + 1 < _traces && _now - _trace[old + 1].ms >= StepMs) ++old;
    if (old == 0 && _traces == int(_trace.size())) old = 1;
    std::copy(_trace.begin() + old, _trace.begin() + _traces, _trace.begin());
    _traces -= old;
    _trace[_traces++] = {_now, y, y, y};
}

// Where the finger was 0.1 s ago.
int TalkSlide::yBefore(int y) const
{
    return _traces > ClearTraces ? _trace[_traces - 1 - ClearTraces].y : _traces > 0 ? _trace[0].y : y;
}

// Where the finger was before it became faster than a drift. The slider stays exactly with the finger if that is hardly
// another place, and if the finger never was faster, because then it slides slowly all the time.
int TalkSlide::slideStart(int y) const
{
    for (int i = 0; i < _traces; ++i) {
        const int later = i + ClearTraces < _traces ? _trace[i + ClearTraces].y : y;
        if (std::abs(later - _trace[i].y) < ClearPx) continue;
        return std::abs(_trace[i].y - _trace[0].y) < ClearPx ? _trace[0].y : _trace[i].y;
    }
    return _trace[0].y;
}

// Puts the slider back where it belongs while the finger rests, and leaves it alone while the finger slides.
void TalkSlide::settle(int y)
{
    int highest = y;
    int lowest  = y;
    for (int i = 0; i < _traces; ++i) {
        highest = std::min(highest, _trace[i].highest);
        lowest  = std::max(lowest, _trace[i].lowest);
    }
    const bool slid = _slides;
    _slides         = lowest - highest >= StepPx || (slid && std::abs(y - yBefore(y)) >= ClearPx);
    if (_slides && slid) return;

    float middle = _slides ? slideStart(y) : _trace[0].y;
    // At an end, the way back counts from the furthest point, as during a slide.
    if (_place == Place::Up) middle = highest + TravelPx;
    if (_place == Place::Down) middle = lowest - TravelPx;
    middle = std::clamp(middle, y - TravelPx, y + TravelPx);
    _slack += _middle - middle;
    _middle = middle;
}

void TalkSlide::showHints()
{
    _hints    = true;
    _hints_at = _now;
}

}  // namespace model
