/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "monitor_link.h"
#include <apps/common/usb/script_drive.h>
#include <tusb.h>

namespace {

constexpr uint8_t PortInterface    = 0;  // And 1.
constexpr uint8_t DriveInterface   = 2;
constexpr uint8_t PortNotify       = 0x81;
constexpr uint8_t PortNotifyBytes  = 8;
constexpr uint8_t DriveEndpointOut = 0x02;
constexpr uint8_t DriveEndpointIn  = 0x82;
constexpr uint8_t PortEndpointOut  = 0x03;
constexpr uint8_t PortEndpointIn   = 0x83;

constexpr int ConfigBytes            = TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MSC_DESC_LEN;
constexpr uint8_t ConfigDescriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 3, 0, ConfigBytes, 0, 500),
    TUD_CDC_DESCRIPTOR(PortInterface, usb::Device::ProductString, PortNotify, PortNotifyBytes, PortEndpointOut,
                       PortEndpointIn, 64),
    TUD_MSC_DESCRIPTOR(DriveInterface, 0, DriveEndpointOut, DriveEndpointIn, 64),
};
static_assert(sizeof(ConfigDescriptor) == ConfigBytes);

// The program on the Mac looks for this product: see ../mac/stopwatch_monitor.c. The ID is TinyUSB's example for a
// serial port with a drive.
constexpr usb::Device::Info DeviceInfo = {
    .productId     = 0x4003,
    .version       = 0x0100,
    .product       = "StopWatch Monitor",
    .configuration = ConfigDescriptor,
};

}  // namespace

namespace usb {

bool MonitorLink::start()
{
    if (_device) return true;
    insertScriptDrive();
    if (!_device.emplace().start(DeviceInfo)) stop();
    return _device.has_value();
}

void MonitorLink::stop()
{
    _device.reset();
}

std::size_t MonitorLink::read(char* bytes, std::size_t size)
{
    return _device && tud_cdc_available() ? tud_cdc_read(bytes, size) : 0;
}

}  // namespace usb
