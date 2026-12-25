// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file board_display.cpp
 * @brief The CYD's screen (ESP32-2432S028R): an ILI9341 display and an XPT2046 resistive touch
 *        controller, each on its own SPI bus, described to LovyanGFX.
 */
#include "platform/esp32/board_display.h"

#include <cstdint>  // uint8_t

#include "platform/cyd/platform_config.h"

namespace {

/**
 * @brief LovyanGFX description of the CYD's display, backlight and touch hardware.
 *
 * LovyanGFX is configured by building a device class out of parts: a bus (how bytes reach
 * the chip), a panel (which chip it is and its size), a light (the backlight) and a touch
 * controller. Each part has a config struct; the constructor fills them in from
 * platform_config.h and plugs the parts together. Nothing talks to hardware until init().
 */
class CydDisplay : public lgfx::LGFX_Device {
public:
    /**
     * @brief Fills in every part's config and connects the parts. Does not touch hardware.
     */
    CydDisplay() {
        configure_bus();
        configure_panel();
        configure_backlight();
        configure_touch();
        setPanel(&panel_);  // the panel is the device's root; bus, light and touch hang off it
    }

private:
    lgfx::Bus_SPI bus_;            ///< SPI bus the panel is on.
    lgfx::Panel_ILI9341 panel_;    ///< The display chip.
    lgfx::Light_PWM backlight_;    ///< Backlight, dimmable with PWM.
    lgfx::Touch_XPT2046 touch_;    ///< Resistive touch chip, on its own SPI bus.

    /**
     * @brief Display SPI bus: which ESP32 SPI peripheral, which pins, how fast.
     */
    void configure_bus() {
        auto cfg = bus_.config();  // start from LovyanGFX's defaults, then override
        cfg.spi_host = HSPI_HOST;  // the ESP32's second SPI peripheral; the display pins are wired to it
        cfg.spi_mode = 0;          // clock idles low, data read on the rising edge (what the ILI9341 expects)
        cfg.freq_write = platform_cfg::kDisplayWriteHz;
        cfg.freq_read = platform_cfg::kDisplayReadHz;
        cfg.spi_3wire = false;     // separate MOSI and MISO wires, not one shared data wire
        cfg.use_lock = true;       // lock the bus while drawing, in case another task uses SPI
        cfg.dma_channel = SPI_DMA_CH_AUTO;  // let the driver pick a DMA channel for fast transfers
        cfg.pin_sclk = platform_cfg::kPinSCLK;
        cfg.pin_mosi = platform_cfg::kPinMOSI;
        cfg.pin_miso = platform_cfg::kPinMISO;
        cfg.pin_dc = platform_cfg::kPinDC;
        bus_.config(cfg);
        panel_.setBus(&bus_);
    }

    /**
     * @brief Display panel: chip select, reset, size and color settings.
     */
    void configure_panel() {
        auto cfg = panel_.config();
        cfg.pin_cs = platform_cfg::kPinCS;
        cfg.pin_rst = platform_cfg::kPinRESET;  // -1: no reset wire, so LovyanGFX resets in software
        cfg.pin_busy = -1;                      // the ILI9341 has no busy signal
        // The chip's memory and the visible glass are the same size on this panel, both portrait.
        cfg.memory_width = platform_cfg::kPanelNativeWidth;
        cfg.memory_height = platform_cfg::kPanelNativeHeight;
        cfg.panel_width = platform_cfg::kPanelNativeWidth;
        cfg.panel_height = platform_cfg::kPanelNativeHeight;
        cfg.offset_x = 0;
        cfg.offset_y = 0;
        cfg.offset_rotation = 0;  // landscape is applied later with setRotation(kRotation)
        cfg.readable = true;      // MISO is wired, so pixels can be read back
        cfg.invert = platform_cfg::kPanelInvert;
        cfg.rgb_order = false;    // false = RGB; set true if red and blue come out swapped
        cfg.dlen_16bit = false;   // 8-bit SPI transfers
        cfg.bus_shared = false;   // nothing else (like an SD card) shares the display's bus
        panel_.config(cfg);
    }

    /**
     * @brief Backlight on GPIO 21, driven by the ESP32's LEDC PWM hardware.
     */
    void configure_backlight() {
        auto cfg = backlight_.config();
        cfg.pin_bl = platform_cfg::kPinBacklight;
        cfg.invert = false;  // high = on
        cfg.freq = platform_cfg::kBacklightPwmHz;
        cfg.pwm_channel = platform_cfg::kBacklightPwmChannel;
        backlight_.config(cfg);
        panel_.setLight(&backlight_);
    }

    /**
     * @brief XPT2046 touch controller on its own SPI bus, with raw-to-pixel calibration.
     */
    void configure_touch() {
        auto cfg = touch_.config();
        cfg.spi_host = VSPI_HOST;  // the ESP32's other SPI peripheral, so touch doesn't share with the display
        cfg.bus_shared = false;    // own wires: LovyanGFX doesn't need to pause drawing to read touch
        cfg.freq = platform_cfg::kTouchHz;
        cfg.pin_sclk = platform_cfg::kPinTouchSCLK;
        cfg.pin_mosi = platform_cfg::kPinTouchMOSI;
        cfg.pin_miso = platform_cfg::kPinTouchMISO;
        cfg.pin_cs = platform_cfg::kPinTouchCS;
        cfg.pin_int = platform_cfg::kPinTouchIRQ;
        // Raw readings at the edges of the glass; LovyanGFX maps them to pixel coordinates.
        cfg.x_min = platform_cfg::kTouchRawXMin;
        cfg.x_max = platform_cfg::kTouchRawXMax;
        cfg.y_min = platform_cfg::kTouchRawYMin;
        cfg.y_max = platform_cfg::kTouchRawYMax;
        cfg.offset_rotation = 0;  // try 2 if taps come out mirrored after setRotation()
        touch_.config(cfg);
        panel_.setTouch(&touch_);
    }
};

/** The one display device. Constructing it only fills in configs, so it's safe at file scope. */
CydDisplay s_tft;

/** Memory LVGL renders into, a few lines at a time. 2 bytes per pixel (RGB565). */
uint8_t s_draw_buf[platform_cfg::kDisplayWidth * platform_cfg::kDrawBufLines * 2];

}  // namespace

/**
 * @brief Hands the shared HAL this board's screen. See board_display.h.
 */
bool board_display(BoardDisplay* out) {
    *out = BoardDisplay{&s_tft,
                        platform_cfg::kDisplayWidth,
                        platform_cfg::kDisplayHeight,
                        platform_cfg::kRotation,  // portrait panel -> landscape
                        platform_cfg::kBacklightBrightness,
                        s_draw_buf,
                        sizeof(s_draw_buf),
                        /*calibrate_touch=*/true};
    return true;
}
