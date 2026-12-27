/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_private/usb_phy.h>
#include <cstdint>

namespace usb {

// Call first at startup. If the watch restarted while an app had the port, the chip still has the serial port switched
// off, and the watch could not be flashed over USB.
void restoreSerialPort();

/**
 * @brief Takes the USB port from the built-in serial port and runs TinyUSB on it, and gives it back at the end.
 *
 * What the computer sees comes from the app: its name, and a configuration that may use the classes switched on in
 * tusb_config.h. There is only one port, so only one Device may exist at a time.
 */
class Device {
public:
    struct Info {
        uint16_t productId;            // Together with the vendor ID of Espressif. Another one for every configuration.
        uint16_t version;              // Binary coded decimal.
        const char* product;           // ASCII, 32 characters at most.
        const uint8_t* configuration;  // Must stay valid.
    };
    // Index of the product name in a configuration.
    static constexpr uint8_t ProductString = 2;
    static constexpr UBaseType_t Priority  = 12;
    static constexpr BaseType_t Core       = 1;  // The UI runs on core 0.

    Device() = default;
    ~Device();
    Device(const Device&)            = delete;
    Device& operator=(const Device&) = delete;

    // Returns false if anything fails. The destructor restores the serial port in any case.
    bool start(const Info& info);
    // Leaves the bus at once. The stack runs on until the destructor, so other tasks may still call it.
    void disconnect();
    // The computer has configured the device and the bus is active.
    static bool isActive();
    // The computer has configured the device, but sleeps.
    static bool isSuspended();

private:
    usb_phy_handle_t _phy = nullptr;
    bool _stack_started   = false;
};

}  // namespace usb
