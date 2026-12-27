/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_talk.h"
#include <icon_talk.h>
#include <esp_timer.h>
#include <mooncake_log.h>
#include <algorithm>
#include <cmath>

using namespace mooncake;
using talk::Mode;
using Phase = model::TalkSession::Phase;

namespace {

static_assert(talk::theme::PressMs == model::TalkInput::HoldMs);
static_assert(talk::theme::TravelPx == model::TalkSlide::TravelPx);
static_assert(talk::theme::BackPx == model::TalkSlide::BackPx);

constexpr uint32_t ConnectMs = 1500;   // A connected computer needs about 0.8 s to find the microphone.
constexpr float SlowMs       = 15.5f;  // A frame lasts 16.9 ms.
constexpr float FastMs       = 11.5f;
constexpr uint32_t LeaveMs   = 1000;  // Leave even if the animation does not end.

// Peaks of a quiet room stay below the first, normal speech near the watch comes close to the second.
constexpr float QuietDb = -44.0f;
constexpr float VoiceDb = -18.0f;

// How lively the picture is, not how loud the sound is: flat at both ends, so that noise leaves it calm.
float level_to_unit(int level)
{
    if (level <= 0) return 0.0f;
    const float db   = 20.0f * std::log10(level / 32768.0f);
    const float part = std::clamp((db - QuietDb) / (VoiceDb - QuietDb), 0.0f, 1.0f);
    return part * part * (3.0f - 2.0f * part);
}

// Drawing from PSRAM would be too slow for a smooth picture.
template <typename T, typename... Args>
std::unique_ptr<T, void (*)(T*)> make_in_fast_memory(Args&&... args)
{
    void* memory = heap_caps_malloc_prefer(sizeof(T), 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT);
    return {new (memory) T(std::forward<Args>(args)...), [](T* object) {
                object->~T();
                heap_caps_free(object);
            }};
}

}  // namespace

AppTalk::AppTalk()
{
    setAppInfo().name = "Talk";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_talk);
}

void AppTalk::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppTalk::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    // The usual click and vibration of a button press would be heard in the recording.
    _button_config = GetHAL().getButtonConfig();
    GetHAL().setButtonConfig({.sfxEnabled = false, .vibrateEnabled = false});

    _brightness       = GetHAL().getBackLightBrightness();
    _shown_brightness = _brightness;
    _leaving          = false;
    _state            = {};
    _controls         = {};
    _draw_ms          = 0.0f;
    _slow             = false;

    _display = GetHAL().openDirectDisplay();
    if (!_display) {
        close();
        return;
    }
    _ui  = make_in_fast_memory<talk::TalkUi>(*_display, _display->strips());
    _mic = std::make_unique<usb::UsbMic>();

    _failed      = !_mic->start();
    _open_time   = GetHAL().millis();
    _last_active = _open_time;
}

void AppTalk::onRunning()
{
    // One turn per refresh of the panel. Only drawing waits here: audio, buttons and touch have their own task.
    _display->waitForRefresh();

    // Keeps the button state fresh for the launcher.
    GetHAL().updateButtonStates();

    const auto now   = GetHAL().millis();
    const auto touch = GetHAL().getTouchPoint();
    const auto event = _controls.update({
        .now    = now,
        .yellow = GetHAL().isButtonADown(),
        .blue   = GetHAL().isButtonBDown(),
        .touch  = touch.num > 0,
        .x      = touch.x,
        .y      = touch.y,
    });
    if (event == model::TalkEvent::Leave && !_leaving) {
        _leaving    = true;
        _leave_time = now;
    }
    if (_leaving) {
        _mic->forbidTalk();
    } else {
        _mic->allowTalk();
    }
    if (touch.num > 0) _finger_y = touch.y;
    updateScreen(_mic->status(), now);
    if (_leaving && (_ui->closed() || now - _leave_time >= LeaveMs)) close();
}

void AppTalk::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _mic.reset();
    _ui.reset();
    _display.reset();
    GetHAL().setButtonConfig(_button_config);
    setBrightness(_brightness);

    // The launcher must repaint the pixels drawn here.
    GetHAL().invalidateMooncakeFrame();
}

void AppTalk::updateScreen(const usb::UsbMic::Status& status, uint32_t now)
{
    if (_controls.active()) _last_active = now;

    Mode mode = Mode::Muted;
    if (_failed) {
        mode = Mode::Failed;
    } else if (!status.connected) {
        mode = now - _open_time < ConnectMs ? Mode::Starting : Mode::NotConnected;
    } else if (status.phase == Phase::LetGo) {
        mode = Mode::LetGo;
    } else if (status.phase == Phase::Talking) {
        mode = Mode::Talking;
    } else if (status.phase == Phase::HandsFree) {
        mode = Mode::HandsFree;
    } else if (status.phase == Phase::Tail) {
        mode = Mode::Tail;
    }
    if (mode != _state.mode) _last_active = now;

    // From the newest place of the finger, so that the slider is there in this very frame.
    const float lift = std::clamp((status.middle - _finger_y) / model::TalkSlide::TravelPx, -1.0f, 1.0f);

    _state = {
        .mode       = mode,
        .leaving    = _leaving,
        .connected  = status.connected,
        .listening  = status.listening,
        .blocked    = mode == Mode::Muted && status.blocked,
        .pressing   = status.pressing,
        .slow       = _slow,
        .slide      = {.hints = status.hints, .follows = status.follows, .lift = lift},
        .level      = level_to_unit(_mic->takeLevel()),
        .battery    = GetHAL().getBatteryLevel(),
        .brightness = _brightness,
        .now        = now,
        .idleMs     = now - _last_active,
    };

    if (GetHAL().takeMooncakeFrameOverwritten()) _ui->invalidate();
    const int64_t start = esp_timer_get_time();
    _ui->update(_state);
    _draw_ms += ((esp_timer_get_time() - start) / 1000.0f - _draw_ms) * 0.05f;
    if (_draw_ms > SlowMs) _slow = true;
    if (_draw_ms < FastMs) _slow = false;
    setBrightness(_ui->brightness());
}

void AppTalk::setBrightness(int brightness)
{
    if (_shown_brightness == brightness) return;
    _shown_brightness = brightness;
    GetHAL().setBackLightBrightness(brightness);
}
