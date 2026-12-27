/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "direct_display.h"
#include <mooncake_log.h>

using namespace mcui::render;

namespace {

constexpr const char* Tag    = "DirectDisplay";
constexpr uint32_t TimeoutMs = 20;  // A little more than one refresh. Without the signal, frames still go on.

}  // namespace

DirectDisplay::DirectDisplay(LGFX_Device& device, gpio_num_t tear_pin, std::function<void()> on_close)
    : _device(device), _tear_pin(tear_pin), _on_close(std::move(on_close))
{
}

DirectDisplay::~DirectDisplay()
{
    if (_attached) {
        gpio_isr_handler_remove(_tear_pin);
        gpio_set_intr_type(_tear_pin, GPIO_INTR_DISABLE);
    }
    _device.waitDMA();
    _on_close();
}

bool DirectDisplay::start()
{
    for (auto& strip : _strips) {
        strip.reset(static_cast<uint16_t*>(heap_caps_aligned_calloc(32, _device.width() * StripRows, sizeof(uint16_t),
                                                                    MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)));
        if (!strip) {
            mclog::tagError(Tag, "no memory for the strips");
            return false;
        }
    }

    // The service for the interrupts of the pins is there since the start of the watch.
    _refresh  = xSemaphoreCreateBinaryStatic(&_refresh_storage);
    _attached = gpio_set_intr_type(_tear_pin, GPIO_INTR_POSEDGE) == ESP_OK &&
                gpio_isr_handler_add(_tear_pin, onRefresh, this) == ESP_OK;
    if (!_attached) mclog::tagWarn(Tag, "no refresh signal, frames may be torn");
    return true;
}

void DirectDisplay::onRefresh(void* context)
{
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(static_cast<DirectDisplay*>(context)->_refresh, &wake);
    if (wake) portYIELD_FROM_ISR();
}

std::array<Surface, 2> DirectDisplay::strips() const
{
    const auto surface = [this](const Strip& strip) {
        const int16_t width = _device.width();
        return Surface{strip.get(), width, StripRows, width, PixelFormat::kRgb565Swapped};
    };
    return {surface(_strips[0]), surface(_strips[1])};
}

void DirectDisplay::waitForRefresh()
{
    xSemaphoreTake(_refresh, pdMS_TO_TICKS(TimeoutMs));
}

DisplayCaps DirectDisplay::Caps() const
{
    return {.width   = static_cast<int16_t>(_device.width()),
            .height  = static_cast<int16_t>(_device.height()),
            .align_x = 2,
            .align_y = 2,
            .format  = PixelFormat::kRgb565Swapped};
}

void DirectDisplay::BeginFrame(const Rect&)
{
    _device.startWrite();
    _device.setSwapBytes(false);
}

void DirectDisplay::WaitSurfaceReady(const Surface& surface)
{
    if (surface.BytesData() != _sending) return;
    _device.waitDMA();
    _sending = nullptr;
}

void DirectDisplay::Present(const Rect& area, const Surface& source)
{
    // This waits until the other strip has been sent.
    _device.pushImageDMA(area.x, area.y, area.width, area.height, source.pixels);
    _sending = source.BytesData();
}

void DirectDisplay::EndFrame()
{
    _device.waitDMA();
    _sending = nullptr;
    _device.endWrite();
}
