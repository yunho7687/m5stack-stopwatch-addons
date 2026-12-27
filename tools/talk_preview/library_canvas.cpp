/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
// The library's own canvas, but it counts the texts that it cuts in our log, where the tool can see them.
#include "command_log.h"
#include <mooncake_ui/render/canvas.h>
#define truncated_text_count_ preview::command_log.cut_texts
#include <canvas.cc>
