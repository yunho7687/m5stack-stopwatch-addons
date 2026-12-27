/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "model/mac_stats.h"
#include "usb/monitor_link.h"
#include "view/monitor_ui.h"
#include <apps/common/key_manager/key_manager.h>
#include <hal/direct_display.h>
#include <mooncake.h>
#include <cstdint>
#include <memory>

/**
 * @brief Shows the load, temperature, memory and power of the Mac at the other end of the USB cable.
 *
 */
class AppMonitor : public mooncake::AppAbility {
public:
    AppMonitor();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    usb::MonitorLink _link;
    model::MacFeed _feed;
    input::KeyManager _keys;
    std::unique_ptr<DirectDisplay> _display;
    std::unique_ptr<monitor::MonitorUi> _ui;
    monitor::Mode _mode   = monitor::Mode::Starting;
    bool _failed          = false;
    bool _leaving         = false;
    int _brightness       = 0;
    int _shown_brightness = 0;
    uint32_t _wait_since  = 0;  // Since then the Mac is expected to send.
    uint32_t _leave_time  = 0;
    uint32_t _last_active = 0;

    monitor::Mode chooseMode(uint32_t now);
    void setBrightness(int brightness);
};
