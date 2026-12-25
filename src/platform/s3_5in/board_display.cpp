// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file board_display.cpp
 * @brief The Freenove 5" board's screen: an 800x480 RGB panel with a frame buffer in PSRAM, and
 *        GT911 (capacitive, IPS model) or XPT2046 (resistive, TN model) touch.
 */
#include "platform/esp32/board_display.h"

#include <Arduino.h>  // Serial, psramFound()

#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>    // not pulled in by LovyanGFX.hpp
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>  // not pulled in by LovyanGFX.hpp

#include <cstdint>  // uint8_t

#include "platform/s3_5in/platform_config.h"

namespace {

/**
 * @brief LovyanGFX description of the board's panel, backlight and touch hardware.
 *
 * Unlike the small CYD's display, this panel has no memory of its own: the ESP32-S3 streams
 * the whole picture to it continuously from a frame buffer in PSRAM.
 */
class FreenoveDisplay : public lgfx::LGFX_Device {
public:
    /** @brief Fills in every part's config and connects the parts. Does not touch hardware. */
    FreenoveDisplay() {
        configure_panel();
        configure_bus();
        configure_backlight();
        configure_touch();
        setPanel(&panel_);
    }

private:
    lgfx::Bus_RGB bus_;          ///< The parallel bus that streams pixels.
    lgfx::Panel_RGB panel_;      ///< The frame buffer behind it.
    lgfx::Light_PWM backlight_;  ///< Backlight, dimmable with PWM.
#if FLIGHTWALL_PANEL_TN
    lgfx::Touch_XPT2046 touch_;  ///< Resistive touch chip.
#else
    lgfx::Touch_GT911 touch_;    ///< Capacitive touch chip.
#endif

    /** @brief Panel size, and keeping the frame buffer in PSRAM. */
    void configure_panel() {
        auto cfg = panel_.config();
        cfg.memory_width = platform_cfg::kDisplayWidth;
        cfg.memory_height = platform_cfg::kDisplayHeight;
        cfg.panel_width = platform_cfg::kDisplayWidth;
        cfg.panel_height = platform_cfg::kDisplayHeight;
        cfg.offset_x = 0;
        cfg.offset_y = 0;
        panel_.config(cfg);
    }

    /** @brief The RGB bus: data and sync pins, and the panel's timing. */
    void configure_bus() {
        auto cfg = bus_.config();
        cfg.panel = &panel_;
        for (int i = 0; i < 16; ++i) {
            cfg.pin_data[i] = platform_cfg::kPinData[i];
        }
        cfg.pin_henable = platform_cfg::kPinDe;
        cfg.pin_vsync = platform_cfg::kPinVsync;
        cfg.pin_hsync = platform_cfg::kPinHsync;
        cfg.pin_pclk = platform_cfg::kPinPclk;
        cfg.freq_write = platform_cfg::kPclkHz;
        cfg.hsync_polarity = false;  // sync lines idle low
        cfg.vsync_polarity = false;
        cfg.hsync_front_porch = platform_cfg::kHsyncFrontPorch;
        cfg.hsync_pulse_width = platform_cfg::kHsyncPulseWidth;
        cfg.hsync_back_porch = platform_cfg::kHsyncBackPorch;
        cfg.vsync_front_porch = platform_cfg::kVsyncFrontPorch;
        cfg.vsync_pulse_width = platform_cfg::kVsyncPulseWidth;
        cfg.vsync_back_porch = platform_cfg::kVsyncBackPorch;
        cfg.pclk_active_neg = true;  // the panel reads data on the falling edge
        cfg.de_idle_high = false;
        cfg.pclk_idle_high = false;
        bus_.config(cfg);
        panel_.setBus(&bus_);
    }

    /** @brief Backlight, driven by the ESP32's LEDC PWM hardware. */
    void configure_backlight() {
        auto cfg = backlight_.config();
        cfg.pin_bl = platform_cfg::kPinBacklight;
        cfg.invert = false;  // high = on
        cfg.freq = platform_cfg::kBacklightPwmHz;
        cfg.pwm_channel = platform_cfg::kBacklightPwmChannel;
        backlight_.config(cfg);
        panel_.setLight(&backlight_);
    }

    /** @brief The model's touch controller. */
    void configure_touch() {
        auto cfg = touch_.config();
        cfg.bus_shared = false;  // drawing never has to pause for touch
        cfg.freq = platform_cfg::kTouchHz;
        cfg.pin_int = -1;        // not used; the chip is polled
#if FLIGHTWALL_PANEL_TN
        cfg.spi_host = SPI2_HOST;
        cfg.pin_sclk = platform_cfg::kPinTouchSclk;
        cfg.pin_mosi = platform_cfg::kPinTouchMosi;
        cfg.pin_miso = platform_cfg::kPinTouchMiso;
        cfg.pin_cs = platform_cfg::kPinTouchCs;
        cfg.x_min = platform_cfg::kTouchRawXMin;
        cfg.x_max = platform_cfg::kTouchRawXMax;
        cfg.y_min = platform_cfg::kTouchRawYMin;
        cfg.y_max = platform_cfg::kTouchRawYMax;
        cfg.offset_rotation = 0;
#else
        cfg.i2c_port = platform_cfg::kTouchI2cPort;
        cfg.i2c_addr = platform_cfg::kTouchI2cAddr;
        cfg.pin_sda = platform_cfg::kPinTouchSda;
        cfg.pin_scl = platform_cfg::kPinTouchScl;
        cfg.pin_rst = platform_cfg::kPinTouchReset;
        // The chip already reports pixel coordinates.
        cfg.x_min = 0;
        cfg.x_max = platform_cfg::kDisplayWidth - 1;
        cfg.y_min = 0;
        cfg.y_max = platform_cfg::kDisplayHeight - 1;
        cfg.offset_rotation = platform_cfg::kTouchOffsetRotation;
#endif
        touch_.config(cfg);
        panel_.setTouch(&touch_);
    }
};

/** The one display device. Constructing it only fills in configs, so it's safe at file scope. */
FreenoveDisplay s_tft;

/** Memory LVGL renders into, a few lines at a time. 2 bytes per pixel (RGB565). */
uint8_t s_draw_buf[platform_cfg::kDisplayWidth * platform_cfg::kDrawBufLines * 2];

}  // namespace

/**
 * @brief Hands the shared HAL this board's screen. See board_display.h.
 */
bool board_display(BoardDisplay* out) {
    if (!psramFound()) {  // without it there is nowhere to put the frame buffer
        Serial.println("Display: no PSRAM found; check board_build.arduino.memory_type in platformio.ini");
        return false;
    }
    *out = BoardDisplay{&s_tft,
                        platform_cfg::kDisplayWidth,
                        platform_cfg::kDisplayHeight,
                        platform_cfg::kRotation,
                        platform_cfg::kBacklightBrightness,
                        s_draw_buf,
                        sizeof(s_draw_buf),
                        /*calibrate_touch=*/FLIGHTWALL_PANEL_TN != 0};
    return true;
}
