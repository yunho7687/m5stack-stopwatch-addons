/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "model/talk_controls.h"
#include "usb/usb_mic.h"
#include "view/talk_ui.h"
#include <hal/direct_display.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <cstdint>
#include <memory>

/**
 * @brief Push-to-talk USB microphone: the computer hears the watch only while the owner talks.
 *
 */
class AppTalk : public mooncake::AppAbility {
public:
    AppTalk();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    model::TalkControls _controls;  // Only for leaving and for waking the screen; the audio task has its own.
    std::unique_ptr<usb::UsbMic> _mic;
    std::unique_ptr<DirectDisplay> _display;
    std::unique_ptr<talk::TalkUi, void (*)(talk::TalkUi*)> _ui{nullptr, nullptr};
    Hal::ButtonConfig _button_config;
    talk::State _state;
    int _finger_y         = 0;
    float _draw_ms        = 0.0f;  // Time to draw one frame, smoothed.
    bool _slow            = false;
    bool _failed          = false;
    bool _leaving         = false;
    int _brightness       = 0;
    int _shown_brightness = 0;
    uint32_t _open_time   = 0;
    uint32_t _leave_time  = 0;
    uint32_t _last_active = 0;

    void updateScreen(const usb::UsbMic::Status& status, uint32_t now);
    void setBrightness(int brightness);
};
