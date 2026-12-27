/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/render/display_list.h>
#include <cstdint>

namespace preview {

/**
 * @brief What the components on this thread added to the display list. Canvas drops commands without a word when an id
 * is used twice or the list is full, and cuts long texts, so the tool replaces a part of it to see that.
 */
struct CommandLog {
    const mcui::render::DisplayList* list = nullptr;  // The list that was drawn into last.
    uint32_t duplicates                   = 0;
    uint32_t overflows                    = 0;
    uint32_t cut_texts                    = 0;  // Canvas keeps 24 bytes of a text and drops the rest.
    uint32_t bad_id                       = 0;  // One of the ids that were dropped.
};

extern thread_local CommandLog command_log;

}  // namespace preview
