// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file hal_cyd.cpp
 * @brief hal.h for the CYD (ESP32-2432S028R): an ILI9341 display and an XPT2046 touch
 *        controller, each on its own SPI bus, driven through LovyanGFX. Time comes from
 *        Arduino's millis() and delay().
 */
#include "app/hal.h"

#include <Arduino.h>  // millis(), delay()
#include <Preferences.h>
#include <lvgl.h>

#define LGFX_USE_V1  // select LovyanGFX's current (v1) API; must come before the include
#include <LovyanGFX.hpp>

#include <cstdint>  // int32_t, uint8_t, uint16_t, uint32_t

#include "app/strings.h"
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

/** Values in a touch calibration: a raw x and y for each of the four corners. */
constexpr size_t kCalibrationValues = 8;

/**
 * @brief Whether the screen is held down for kRecalibrateHoldMs, asking to calibrate again.
 *
 * @return True if it was held the whole time.
 */
bool held_at_startup() {
    uint16_t x = 0;
    uint16_t y = 0;
    const uint32_t started = millis();
    while (millis() - started < platform_cfg::kRecalibrateHoldMs) {
        if (!s_tft.getTouchRaw(&x, &y)) {
            return false;  // not touched (or let go): the normal start, with no delay
        }
        delay(platform_cfg::kWifiPollMs / 10);
    }
    return true;
}

/**
 * @brief Teaches the touch controller where the screen's corners are.
 *
 * Resistive panels differ in which way their readings run, and in their range, so the values in
 * platform_config.h can put taps in the wrong place. The first start asks the user to tap the
 * four corners and saves the readings in flash; later starts reuse them.
 */
void calibrate_touch() {
    uint16_t values[kCalibrationValues] = {};
    Preferences nvs;
    nvs.begin(platform_cfg::kNvsNamespace, /*readOnly=*/false);
    const bool saved = nvs.getBytesLength(platform_cfg::kNvsTouchKey) == sizeof(values) &&
                       nvs.getBytes(platform_cfg::kNvsTouchKey, values, sizeof(values)) == sizeof(values);
    if (saved && !held_at_startup()) {
        s_tft.setTouchCalibrate(values);
    } else {
        s_tft.fillScreen(TFT_BLACK);
        s_tft.setTextColor(TFT_WHITE, TFT_BLACK);
        s_tft.setTextDatum(lgfx::middle_center);
        s_tft.drawString(strings::kTouchCalibrate, s_tft.width() / 2, s_tft.height() / 2);
        uint16_t x = 0;
        uint16_t y = 0;
        while (s_tft.getTouchRaw(&x, &y)) {
            delay(platform_cfg::kWifiPollMs / 10);  // wait for the finger to lift first
        }
        s_tft.calibrateTouch(values, TFT_WHITE, TFT_BLACK, platform_cfg::kCalibrationMarkSize);  // blocks
        nvs.putBytes(platform_cfg::kNvsTouchKey, values, sizeof(values));
        s_tft.fillScreen(TFT_BLACK);
    }
    nvs.end();
}

/**
 * @brief LVGL flush callback: copies one rendered area to the panel over SPI.
 *
 * LVGL calls this each time it has rendered part of the screen into s_draw_buf.
 *
 * @param disp    Display being flushed; told it's done with lv_display_flush_ready().
 * @param area    Screen rectangle the pixels belong to (inclusive coordinates).
 * @param px_map  Rendered pixels for @p area, row by row, in LVGL's RGB565 format.
 */
void flush_to_panel(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    const uint32_t w = lv_area_get_width(area);
    const uint32_t h = lv_area_get_height(area);

    s_tft.startWrite();  // take the SPI bus for the whole transfer
    s_tft.setAddrWindow(area->x1, area->y1, w, h);  // tell the panel which rectangle comes next
    // rgb565_t tells LovyanGFX the pixels are in the ESP32's native byte order; it swaps them
    // into the big-endian order the panel wants. If colors look like noise, the order is wrong.
    s_tft.writePixels(reinterpret_cast<lgfx::rgb565_t*>(px_map), w * h);
    s_tft.endWrite();

    lv_display_flush_ready(disp);  // LVGL may now reuse s_draw_buf for the next area
}

/**
 * @brief LVGL pointer read callback: reports whether and where the screen is touched.
 *
 * LVGL calls this on its input timer. getTouch() returns already-rotated pixel coordinates.
 *
 * @param indev  Input device being read (unused).
 * @param data   Filled with the touch position and pressed state.
 */
void read_touch(lv_indev_t* /*indev*/, lv_indev_data_t* data) {
    uint16_t x = 0;
    uint16_t y = 0;
    if (s_tft.getTouch(&x, &y)) {  // returns the number of touch points, 0 if not touched
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;  // LVGL keeps the last point for the release
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// hal.h
// ---------------------------------------------------------------------------------------------

/**
 * @brief Milliseconds since boot, from Arduino's millis().
 *
 * millis() is a uint32_t, so it wraps at 2^32 ms (about 49.7 days), exactly as hal.h requires.
 *
 * @return Elapsed time in milliseconds, modulo 2^32.
 */
uint32_t hal_get_tick_ms() {
    return millis();
}

/**
 * @brief Blocks the caller for at least @p ms milliseconds, letting other tasks run.
 *
 * Arduino's delay() hands the CPU to FreeRTOS while waiting, so the Wi-Fi task keeps running.
 *
 * @param ms  Minimum time to block, in milliseconds.
 */
void hal_sleep_ms(uint32_t ms) {
    delay(ms);
}

/**
 * @brief Starts the panel, backlight and touch, and registers them with LVGL.
 *
 * Follows the all-or-nothing contract in hal.h: if the LVGL input device can't be created,
 * the LVGL display is deleted again before returning false.
 *
 * @return True if the display and touch are ready, false otherwise.
 */
bool hal_init_display_and_input() {
    if (!s_tft.init()) {  // resets and configures the panel, turns on the backlight, starts touch
        return false;     // nothing has been registered with LVGL yet
    }
    s_tft.setRotation(platform_cfg::kRotation);  // portrait panel → landscape, for drawing and touch
    s_tft.setBrightness(platform_cfg::kBacklightBrightness);
    calibrate_touch();  // before LVGL draws: it uses the whole screen

    lv_display_t* disp = lv_display_create(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
    if (disp == nullptr) {
        return false;
    }
    lv_display_set_flush_cb(disp, flush_to_panel);
    // Partial mode: LVGL renders kDrawBufLines rows at a time, so the buffer stays small.
    lv_display_set_buffers(disp, s_draw_buf, nullptr, sizeof(s_draw_buf),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* touch = lv_indev_create();
    if (touch == nullptr) {
        lv_display_delete(disp);  // undo the display so the caller sees nothing half-built
        return false;
    }
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, read_touch);
    lv_indev_set_display(touch, disp);
    return true;
}

/**
 * @brief Dims the backlight. LovyanGFX takes 0 to 255.
 *
 * @param percent  0 to 100.
 */
void hal_set_brightness(uint8_t percent) {
    s_tft.setBrightness(static_cast<uint8_t>(percent * platform_cfg::kBacklightBrightness / 100));
}
