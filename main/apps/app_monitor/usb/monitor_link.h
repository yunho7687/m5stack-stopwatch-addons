/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <apps/common/usb/usb_device.h>
#include <cstddef>
#include <optional>

namespace usb {

/**
 * @brief Turns the USB port into a serial port named "StopWatch Monitor", next to the drive with the scripts.
 *
 * There is no microphone here on purpose: macOS makes one its input by itself, and would use the watch instead of its
 * own microphone for as long as the monitor is open.
 */
class MonitorLink {
public:
    // Takes the USB port. Returns false, with the built-in serial port restored, if anything fails.
    bool start();
    void stop();

    // Copies what has arrived. Returns the number of bytes.
    std::size_t read(char* bytes, std::size_t size);

private:
    std::optional<Device> _device;
};

}  // namespace usb
