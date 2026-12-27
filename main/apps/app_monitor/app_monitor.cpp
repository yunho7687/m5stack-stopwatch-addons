/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_monitor.h"
#include <hal/hal.h>
#include <icon_monitor.h>
#include <mooncake_log.h>

using namespace mooncake;
using monitor::Mode;

namespace {

constexpr uint32_t ConnectMs = 1500;  // A connected computer needs about 0.8 s to find the watch.
constexpr uint32_t WaitMs    = 4000;  // The program on the Mac opens the port and sends its first line within this.
constexpr uint32_t LeaveMs   = 1000;  // Leave even if the animation does not end.

}  // namespace

AppMonitor::AppMonitor()
{
    setAppInfo().name = "Monitor";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_monitor);
}

void AppMonitor::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppMonitor::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _brightness       = GetHAL().getBackLightBrightness();
    _shown_brightness = _brightness;
    _leaving          = false;
    _mode             = Mode::Starting;
    _keys             = {};
    _feed.reset();

    _display = GetHAL().openDirectDisplay();
    if (!_display) {
        close();
        return;
    }
    _ui     = std::make_unique<monitor::MonitorUi>(*_display, _display->strips());
    _failed = !_link.start();

    _wait_since  = GetHAL().millis();
    _last_active = _wait_since;
}

void AppMonitor::onRunning()
{
    _display->waitForRefresh();

    const auto key = _keys.update();
    const auto now = GetHAL().millis();
    if (key == input::KeyEvent::GoHome && !_leaving) {
        _leaving    = true;
        _leave_time = now;
    }

    char bytes[128];
    while (const auto count = _link.read(bytes, sizeof(bytes))) _feed.receive({bytes, count}, now);

    const Mode mode = chooseMode(now);
    if (mode != _mode || GetHAL().isButtonADown() || GetHAL().isButtonBDown() || GetHAL().getTouchPoint().num > 0)
        _last_active = now;
    _mode = mode;

    GetHAL().refreshMooncakeFrameIfNeeded(_ui->compositor());
    _ui->update({
        .mode       = _mode,
        .leaving    = _leaving,
        .stats      = _feed.stats(),
        .brightness = _brightness,
        .now        = now,
        .idleMs     = now - _last_active,
    });
    setBrightness(_ui->brightness());
    if (_leaving && (_ui->closed() || now - _leave_time >= LeaveMs)) close();
}

void AppMonitor::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _link.stop();
    _ui.reset();
    _display.reset();
    setBrightness(_brightness);

    // The launcher must repaint the pixels drawn here.
    GetHAL().invalidateMooncakeFrame();
}

Mode AppMonitor::chooseMode(uint32_t now)
{
    if (_failed) return Mode::Failed;
    if (usb::Device::isSuspended()) {
        _wait_since = now;
        _feed.reset();
        return Mode::Asleep;
    }
    if (!usb::Device::isActive()) {
        _feed.reset();
        if (_mode != Mode::Starting) _wait_since = now;  // For the next cable.
        return _mode == Mode::Starting && now - _wait_since < ConnectMs ? Mode::Starting : Mode::NotConnected;
    }
    if (_feed.isFresh(now)) {
        _wait_since = now;
        return Mode::Live;
    }
    const bool had_time = _mode == Mode::Live || _mode == Mode::Waiting || now - _wait_since >= WaitMs;
    return had_time ? Mode::Waiting : Mode::Starting;
}

void AppMonitor::setBrightness(int brightness)
{
    if (_shown_brightness == brightness) return;
    _shown_brightness = brightness;
    GetHAL().setBackLightBrightness(brightness);
}
