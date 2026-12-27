/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "talk_input.h"
#include "talk_slide.h"

namespace model {

/**
 * @brief The buttons and the screen together: the gate for everything the owner does. One of them counts at a time.
 */
class TalkControls {
public:
    struct Raw {
        uint32_t now = 0;  // Milliseconds.
        bool yellow  = false;
        bool blue    = false;
        bool touch   = false;
        int x        = 0;  // Of the touch.
        int y        = 0;
    };

    // Call it every few milliseconds.
    TalkEvent update(const Raw& raw)
    {
        const TalkEvent event = _buttons.update(raw.now, raw.yellow, raw.blue);
        const bool cancels    = event == TalkEvent::Cancel || event == TalkEvent::Leave;
        if (_slide.holding()) {
            // What started push-to-talk ends it. A button that goes down meanwhile must be released before it counts.
            if (cancels)
                _slide.reset();
            else
                _buttons.reset();
        }
        const TalkEvent slid = _slide.update({raw.now, raw.touch, raw.x, raw.y}, !_buttons.active());
        return cancels || slid == TalkEvent::None ? (_slide.holding() ? TalkEvent::None : event) : slid;
    }
    void reset()
    {
        _buttons.reset();
        _slide.reset();
    }

    // The owner is doing something. A finger that rests on the screen is not.
    bool active() const
    {
        return _buttons.active() || _slide.holding() || _slide.hints();
    }
    const TalkInput& buttons() const
    {
        return _buttons;
    }
    const TalkSlide& slide() const
    {
        return _slide;
    }

private:
    TalkInput _buttons;
    TalkSlide _slide;
};

}  // namespace model
