/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <view/state.h>
#include <cstdint>
#include <string>
#include <vector>

namespace preview {

enum class Voice : uint8_t { Silence, Soft, Loud, Speech, Meeting };

/**
 * @brief From this moment on, the screen is told this. What follows from the mode, such as connected, is filled in.
 */
struct Step {
    uint32_t at;
    talk::Mode mode;
    bool listening = true;
    bool blocked   = false;
    bool leaving   = false;
    int battery    = 80;
    bool pressing  = false;
    bool alarm     = false;  // Another screen had the display for a second and drew over it.
    bool hints     = false;
    bool follows   = false;  // The finger moves the slider,
    float from     = 0.0f;   // from here
    float to       = 0.0f;   // to here,
    uint32_t way   = 0;      // in so many milliseconds.
};

struct Scenario {
    std::string name;
    std::vector<Step> steps;
    uint32_t end;
    Voice voice = Voice::Speech;
    // Hours are played in steps of 50 ms, the longest that the components accept. Ends are at 60 fps.
    uint32_t sparse_from  = 0;
    uint32_t sparse_until = 0;

    // Shows one state only, so it is how that state looks when reached directly.
    bool single() const
    {
        return steps.size() == 1;
    }
    bool is_long() const
    {
        return sparse_until > sparse_from;
    }
};

const std::vector<Scenario>& scenarios();

/**
 * @brief Turns a scenario into the State of every frame, with the same result each time.
 */
class Script {
public:
    explicit Script(const Scenario& scenario) : _scenario(scenario)
    {
    }

    // Goes to the next frame. False at the end. "smooth" keeps 60 fps where steps would otherwise be long.
    bool next(bool smooth);

    const talk::State& state() const
    {
        return _state;
    }
    const Step& step() const
    {
        return _scenario.steps[_index];
    }
    bool step_begins() const
    {
        return _step_begins;
    }
    // Time since the last step began.
    uint32_t settled_ms() const
    {
        return _state.now - _step_time;
    }
    // The last frame was one sixtieth of a second ago.
    bool at_60fps() const
    {
        return _at_60fps;
    }

private:
    const Scenario& _scenario;
    talk::State _state;
    std::size_t _index   = 0;
    uint64_t _sixtieths  = 0;
    uint32_t _step_time  = 0;
    uint32_t _skipped_ms = 0;
    bool _started        = false;
    bool _step_begins    = false;
    bool _at_60fps       = true;
};

const char* mode_name(talk::Mode mode);

}  // namespace preview
