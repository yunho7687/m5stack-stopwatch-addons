/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "command_log.h"

namespace preview {
thread_local CommandLog command_log;
}

namespace mcui::render {

// Replaces the function that library_display_list.cpp leaves out.
bool DisplayList::Push(const DrawCmd& cmd)
{
    auto& log         = preview::command_log;
    log.list          = this;
    const auto status = TryPush(cmd);
    if (status == PushStatus::kDuplicateId) ++log.duplicates;
    if (status == PushStatus::kFull) ++log.overflows;
    if (status != PushStatus::kOk) log.bad_id = cmd.id;
    return status == PushStatus::kOk;
}

}  // namespace mcui::render
