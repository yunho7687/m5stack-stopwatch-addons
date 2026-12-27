/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "direct_display.h"
#include "mooncake_display.h"
#include "boot_logo/boot_logo.h"
#include "utils/settings/settings.h"
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <mooncake_log.h>
#include <sdkconfig.h>
#include <M5GFX.h>
#include <lgfx/v1/panel/Panel_AMOLED.hpp>
#include <algorithm>
#include <memory>
#include <new>

static const std::string_view _tag = "HAL-Display";

/* -------------------------------------------------------------------------- */
/*                               Amoled display                               */
/* -------------------------------------------------------------------------- */
static constexpr gpio_num_t cfg_pin_sclk = GPIO_NUM_40;
static constexpr gpio_num_t cfg_pin_io0  = GPIO_NUM_41;
static constexpr gpio_num_t cfg_pin_io1  = GPIO_NUM_42;
static constexpr gpio_num_t cfg_pin_io2  = GPIO_NUM_46;
static constexpr gpio_num_t cfg_pin_io3  = GPIO_NUM_45;
static constexpr gpio_num_t cfg_pin_cs   = GPIO_NUM_39;
static constexpr gpio_num_t cfg_pin_te   = GPIO_NUM_38;
static constexpr gpio_num_t cfg_pin_rst  = GPIO_NUM_NC;

class Panel_CO5300 : public lgfx::Panel_AMOLED {
public:
    Panel_CO5300(void)
    {
        _cfg.memory_width = _cfg.panel_width = 480;
        _cfg.memory_height = _cfg.panel_height = 480;
        _write_depth                           = lgfx::color_depth_t::rgb565_2Byte;
        _read_depth                            = lgfx::color_depth_t::rgb565_2Byte;
    }

    const uint8_t *getInitCommands(uint8_t listno) const override
    {
        static constexpr uint8_t list0[] = {
            0x11, 0 + CMD_INIT_DELAY,
            150,  // Sleep out
            0xC4, 1,
            0x80, 0x35,
            1,    0x80,
            0x44, 2,
            0x01, 0xD2,  // Tear Effect Line = 0x1D2 == 466
            0x53, 1,
            0x20, 0x20,
            0,    0x36,
            1,    0,
            0x51, 1,
            0xA0, 0x29,
            0,    0xff,
            0xff  // end
        };
        switch (listno) {
            case 0:
                return list0;
            default:
                return nullptr;
        }
    }
};

class M5StopWatch : public M5GFX {
    lgfx::Bus_SPI _bus_instance;
    Panel_CO5300 _panel_instance;
    bool _use_framebuffer;

public:
    explicit M5StopWatch(bool use_framebuffer = true) : _use_framebuffer(use_framebuffer)
    {
    }

    // static constexpr int in_i2c_port                   = 0;  // I2C_NUM_0

    bool init_impl(bool use_reset, bool use_clear) override
    {
        {
            auto cfg = _bus_instance.config();

            cfg.freq_write = 80000000;
            cfg.freq_read  = 10000000;  // irrelevant

            cfg.pin_sclk = cfg_pin_sclk;
            cfg.pin_io0  = cfg_pin_io0;
            cfg.pin_io1  = cfg_pin_io1;
            cfg.pin_io2  = cfg_pin_io2;
            cfg.pin_io3  = cfg_pin_io3;

            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;  // SPI_MODE0;
            cfg.spi_3wire   = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;

            _bus_instance.config(cfg);
            _panel_instance.setBus(&_bus_instance);
        }

        {
            auto cfg         = _panel_instance.config();
            cfg.pin_rst      = cfg_pin_rst;
            cfg.pin_cs       = cfg_pin_cs;
            cfg.panel_width  = 468;  // As in the official firmware. 466 of them are seen.
            cfg.panel_height = 466;
            cfg.offset_x     = 6;
            cfg.offset_y     = 0;

            cfg.readable = false;

            _panel_instance.config(cfg);
        }

        setPanel(&_panel_instance);

        lgfx::pinMode(cfg_pin_te, lgfx::pin_mode_t::input_pullup);
        // lgfx::i2c::init(in_i2c_port);

        // io_expander.digitalWrite(PY32_L3B_EN_PIN, 1);
        // io_expander.digitalWrite(PY32_OLED_RST_PIN, 1);

        if (!LGFX_Device::init_impl(use_reset, use_clear)) return false;

        if (_use_framebuffer) enableFrameBuffer(true);

        _panel_instance.setBrightness(128);

        return true;
    }

    bool enableFrameBuffer(bool auto_display = false)
    {
        if (_panel_instance.initPanelFb()) {
            auto fbPanel = _panel_instance.getPanelFb();
            if (fbPanel) {
                fbPanel->setBus(&_bus_instance);
                fbPanel->setAutoDisplay(auto_display);
                setPanel(fbPanel);
                return true;
            }
        }
        return false;
    }

    void disableFrameBuffer()
    {
        auto fbPanel = _panel_instance.getPanelFb();
        if (fbPanel) {
            _panel_instance.deinitPanelFb();
            setPanel(&_panel_instance);
        }
    }

    // Draw straight to the panel, or into the frame buffer again.
    void bypassFrameBuffer(bool bypass)
    {
        waitDisplay();
        auto fbPanel = _panel_instance.getPanelFb();
        if (fbPanel) setPanel(bypass ? static_cast<lgfx::Panel_Device *>(&_panel_instance) : fbPanel);
    }

    void setBrightness(uint8_t brightness)
    {
        _panel_instance.setBrightness(brightness);
    }

    void setTearScanline(uint16_t scanline)
    {
        const uint8_t commands[] = {0x44, 2,   static_cast<uint8_t>(scanline >> 8), static_cast<uint8_t>(scanline),
                                    0xff, 0xff};
        _panel_instance.command_list(commands);
    }
};

static std::unique_ptr<M5StopWatch> _display;

void Hal::display_init()
{
    mclog::tagInfo(_tag, "display init");
    setPowerLed(false);

    _display = std::make_unique<M5StopWatch>();
    if (!_display->init()) {
        mclog::tagError(_tag, "display init failed");
        _display.reset();
    }

    // For the refresh signal of DirectDisplay. The service is never given back. Installed by the first app that needs
    // it, it would stay in the middle of the memory of that app, and the next one would find no gap as large.
    if (const auto error = gpio_install_isr_service(0); error != ESP_OK && error != ESP_ERR_INVALID_STATE)
        mclog::tagError(_tag, "no interrupts from pins: {}", esp_err_to_name(error));

    // Load brightness from settings
    auto brightness = getBackLightBrightness(true);
    setBackLightBrightness(brightness, false);
}

LGFX_Device &Hal::getDisplay()
{
    return *_display;
}

std::unique_ptr<DirectDisplay> Hal::openDirectDisplay()
{
    // The panel reads its lines from the top once per refresh. The signal comes when it has read this many. The first
    // strip is ready later than that, so drawing stays behind the reading, and far ahead of the next refresh.
    constexpr uint16_t start_scanline   = 40;
    constexpr uint16_t default_scanline = 0x1D2;

    _display->bypassFrameBuffer(true);
    _display->setTearScanline(start_scanline);
    auto direct = std::make_unique<DirectDisplay>(*_display, cfg_pin_te, [] {
        _display->setTearScanline(default_scanline);
        _display->bypassFrameBuffer(false);
    });
    if (!direct->start()) direct.reset();
    return direct;
}

void Hal::beginDisplayFrame()
{
    _display->waitDisplay();
    _display->startWrite();
}

void Hal::presentDisplayFrame()
{
    _display->endWrite();
    _display->display();
}

void Hal::setBackLightBrightness(int brightness, bool saveToSettings)
{
    const auto previous = _bl_brightness;
    _bl_brightness      = std::clamp(brightness, 0, 100);
    if (previous == 0 && _bl_brightness > 0) setPowerLed(false);

    const int set_target = _bl_brightness * 255 / 100;
    _display->setBrightness(set_target);
    if (previous > 0 && _bl_brightness == 0) setPowerLed(true);

    if (saveToSettings) {
        Settings settings(std::string(Hal::SettingsNs), true);
        settings.SetInt("bl_lev", _bl_brightness);
        mclog::tagInfo(_tag, "brightness saved to settings: {}", _bl_brightness);
    }
}

int Hal::getBackLightBrightness(bool loadFromSettings)
{
    if (loadFromSettings) {
        Settings settings(std::string(Hal::SettingsNs), false);
        _bl_brightness = settings.GetInt("bl_lev", 80);
        _bl_brightness = std::clamp(_bl_brightness, 10, 100);
        mclog::tagInfo(_tag, "brightness loaded from settings: {}", _bl_brightness);
    }
    return _bl_brightness;
}

void Hal::showBootLogo()
{
    const auto started = millis();
    if (boot_logo::Show(*this, common::FirmwareVersion.data())) {
        mclog::tagInfo(_tag, "boot logo presented in {} ms", millis() - started);
    } else {
        mclog::tagError(_tag, "boot logo rendering failed");
    }
    getDisplay().setAutoDisplay(false);
}
