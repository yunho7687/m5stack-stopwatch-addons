/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

namespace usb {

// The small read-only USB drive next to the microphone or the monitor. It holds what the owner starts by hand: the
// files in app_talk/scripts, which select StopWatch Mic as the system input, and the program in app_monitor/mac. Call
// this before the USB device starts, so that a drive that was ejected last time is there again.
void insertScriptDrive();

}  // namespace usb
