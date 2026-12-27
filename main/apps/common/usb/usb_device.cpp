/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "usb_device.h"
#include <hal/hal.h>
#include <mooncake_log.h>
#include <soc/rtc_cntl_struct.h>
#include <tusb.h>
#include <algorithm>
#include <atomic>
#include <string>

namespace {

constexpr const char* Tag          = "UsbDevice";
constexpr uint32_t DetachMs        = 100;  // Long enough for the computer to notice that the old device left.
constexpr uint32_t TaskStackBytes  = 4096;
constexpr const char* Manufacturer = "M5Stack";
constexpr std::size_t StringLength = 32;

enum StringIndex : uint8_t { StringLanguage, StringManufacturer, StringProduct, StringSerial };
static_assert(StringProduct == usb::Device::ProductString);

// The TinyUSB callbacks have no context argument, and there is only one USB port.
usb::Device::Info current{};
tusb_desc_device_t descriptor{};
std::atomic_bool stopping{false};
std::atomic_bool running{false};

bool selectPhy(usb_phy_controller_t controller, usb_phy_handle_t& handle)
{
    usb_phy_config_t config = {};
    config.controller       = controller;
    config.target           = USB_PHY_TARGET_INT;
    config.otg_mode         = controller == USB_PHY_CTRL_OTG ? USB_OTG_MODE_DEVICE : USB_PHY_MODE_DEFAULT;
    config.otg_speed        = USB_PHY_SPEED_FULL;
    const auto result       = usb_new_phy(&config, &handle);
    if (result != ESP_OK) mclog::tagError(Tag, "usb phy: {}", esp_err_to_name(result));
    return result == ESP_OK;
}

void selectSerialPort()
{
    // Installing the PHY for the serial port switches the pins back. The driver is not needed after that.
    usb_phy_handle_t phy = nullptr;
    if (selectPhy(USB_PHY_CTRL_SERIAL_JTAG, phy)) usb_del_phy(phy);
}

void run(void*)
{
    while (!stopping) tud_task_ext(20, false);
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

/* -------------------------------------------------------------------------- */
/*                              TinyUSB callbacks                             */
/* -------------------------------------------------------------------------- */
extern "C" {

const uint8_t* tud_descriptor_device_cb()
{
    return reinterpret_cast<const uint8_t*>(&descriptor);
}

const uint8_t* tud_descriptor_configuration_cb(uint8_t)
{
    return current.configuration;
}

const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t)
{
    static uint16_t characters[StringLength + 1];
    std::string text;
    switch (index) {
        case StringLanguage:
            characters[0] = (TUSB_DESC_STRING << 8) | 4;
            characters[1] = 0x0409;
            return characters;
        case StringManufacturer:
            text = Manufacturer;
            break;
        case StringProduct:
            text = current.product;
            break;
        case StringSerial:
            text = GetHAL().getFactoryMacString();
            break;
        default:
            return nullptr;
    }
    text.resize(std::min(text.size(), StringLength));
    for (std::size_t i = 0; i < text.size(); ++i) characters[i + 1] = text[i];
    characters[0] = (TUSB_DESC_STRING << 8) | (2 * text.size() + 2);
    return characters;
}

}  // extern "C"

/* -------------------------------------------------------------------------- */
/*                                   Device                                   */
/* -------------------------------------------------------------------------- */
namespace usb {

void restoreSerialPort()
{
    if (RTCCNTL.usb_conf.sw_hw_usb_phy_sel && RTCCNTL.usb_conf.sw_usb_phy_sel) selectSerialPort();
}

bool Device::start(const Info& info)
{
    current    = info;
    descriptor = {
        .bLength            = sizeof(tusb_desc_device_t),
        .bDescriptorType    = TUSB_DESC_DEVICE,
        .bcdUSB             = 0x0200,
        .bDeviceClass       = 0,
        .bDeviceSubClass    = 0,
        .bDeviceProtocol    = 0,
        .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor           = 0x303A,  // Espressif
        .idProduct          = info.productId,
        .bcdDevice          = info.version,
        .iManufacturer      = StringManufacturer,
        .iProduct           = StringProduct,
        .iSerialNumber      = StringSerial,
        .bNumConfigurations = 1,
    };

    // Taking the PHY detaches the serial port.
    if (!selectPhy(USB_PHY_CTRL_OTG, _phy)) return false;
    GetHAL().delay(DetachMs);

    const tusb_rhport_init_t port = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    _stack_started                = tusb_init(0, &port);
    if (!_stack_started) return false;

    stopping = false;
    running  = true;
    if (xTaskCreatePinnedToCore(run, "usb_device", TaskStackBytes, nullptr, Priority, nullptr, Core) == pdPASS)
        return true;
    running = false;
    mclog::tagError(Tag, "cannot start the task");
    return false;
}

void Device::disconnect()
{
    if (_stack_started) tud_disconnect();
}

Device::~Device()
{
    disconnect();
    stopping = true;
    while (running) GetHAL().delay(2);
    if (_stack_started) tusb_deinit(0);

    if (!_phy) return;
    usb_del_phy(_phy);
    GetHAL().delay(DetachMs);
    selectSerialPort();
}

bool Device::isActive()
{
    return tud_mounted() && !tud_suspended();
}

bool Device::isSuspended()
{
    return tud_mounted() && tud_suspended();
}

}  // namespace usb
