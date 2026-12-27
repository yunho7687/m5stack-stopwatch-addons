/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "../component.h"
#include "../spring.h"
#include "../status/swap.h"
#include "../theme.h"
#include <TalkHints.h>
#include <span>

namespace talk {

/**
 * @brief Says in whole sentences what the finger can do now, curved along the edge above and below the figure.
 *
 * As long as an app on the computer reads the microphone, the sentences are there, a little dim, so that nobody has to
 * try something to find them. A touch only makes them brighter: no new text ever comes from it. While the finger
 * slides, the one that it goes to stands out.
 */
class Hints : public Component {
public:
    void animateTo(const State& state) override;
    void update(const State& state, uint32_t dtMs) override;
    void draw(mcui::render::Canvas& canvas, const Frame& frame) override;

private:
    using Words = std::span<const talk_hint::Word>;

    // It keeps its colour, that of the mode it leads to, while it fades.
    struct Hint {
        Words words;
        theme::Color color;

        bool operator==(const Hint& other) const
        {
            return words.data() == other.words.data();
        }
    };

    Swap<Hint> _above;
    Swap<Hint> _below;
    Spring _touch;        // 1 while the finger is there or has just been.
    float _aim   = 0.0f;  // Where the finger slides to, from -1 to 1. Eased, because a change of mode ends it.
    bool _armed  = true;  // The slider has left the end where it switched the last time.
    Mode _mode   = Mode::Starting;
    bool _leaves = false;

    void drawHint(mcui::render::Canvas& canvas, const Frame& frame, uint32_t id, const Swap<Hint>& hint, float aim,
                  float opacity) const;
};

}  // namespace talk
