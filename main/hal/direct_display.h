/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <mooncake_ui/render/display_backend.h>
#include <M5GFX.h>
#include <array>
#include <functional>
#include <memory>

/**
 * @brief Draws straight to the panel, for full-speed animation. One strip is sent while the next one is drawn, and
 * frames start in step with the refresh of the panel, behind the line it is reading, so that no frame is torn.
 *
 * Get it from Hal::openDirectDisplay(). While it exists, everything drawn through Hal::getDisplay() goes straight to
 * the panel too. The copy of the picture in PSRAM does not see any of it, so the next app must repaint the whole
 * screen.
 */
class DirectDisplay final : public mcui::render::IDisplayBackend {
public:
    static constexpr int16_t StripRows = 16;

    DirectDisplay(LGFX_Device& device, gpio_num_t tear_pin, std::function<void()> on_close);
    DirectDisplay(const DirectDisplay&)            = delete;
    DirectDisplay& operator=(const DirectDisplay&) = delete;
    ~DirectDisplay() override;

    bool start();

    // The two strips the compositor must draw into.
    std::array<mcui::render::Surface, 2> strips() const;
    // Returns when the panel starts the next refresh, or at once if it did so since the last call.
    void waitForRefresh();

    mcui::render::DisplayCaps Caps() const override;
    void BeginFrame(const mcui::render::Rect& area) override;
    void WaitSurfaceReady(const mcui::render::Surface& surface) override;
    void Present(const mcui::render::Rect& area, const mcui::render::Surface& source) override;
    void EndFrame() override;

private:
    struct Free {
        void operator()(void* memory) const
        {
            heap_caps_free(memory);
        }
    };
    using Strip = std::unique_ptr<uint16_t, Free>;

    LGFX_Device& _device;
    const gpio_num_t _tear_pin;
    const std::function<void()> _on_close;
    std::array<Strip, 2> _strips;
    const uint8_t* _sending = nullptr;
    StaticSemaphore_t _refresh_storage{};
    SemaphoreHandle_t _refresh = nullptr;
    bool _attached             = false;

    static void onRefresh(void* context);
};
