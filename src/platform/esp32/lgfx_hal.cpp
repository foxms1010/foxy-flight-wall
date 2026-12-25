// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file lgfx_hal.cpp
 * @brief hal.h for every ESP32 board: LovyanGFX for the screen and touch, Arduino's millis()
 *        and delay() for time. The hardware itself comes from the board's board_display().
 */
#include "app/hal.h"

#include <Arduino.h>  // millis(), delay()
#include <lvgl.h>

#include <cstdint>  // uint8_t, uint16_t, uint32_t
#include <ctime>    // time

#include "platform/esp32/board_display.h"
#include "platform/esp32/esp32_config.h"
#include "platform/esp32/touch_calibration.h"

namespace {

BoardDisplay s_board = {};  ///< The board's screen, set by hal_init_display_and_input().

/**
 * @brief LVGL flush callback: copies one rendered area to the panel.
 *
 * LVGL calls this each time it has rendered part of the screen into the draw buffer.
 *
 * @param disp    Display being flushed; told it's done with lv_display_flush_ready().
 * @param area    Screen rectangle the pixels belong to (inclusive coordinates).
 * @param px_map  Rendered pixels for @p area, row by row, in LVGL's RGB565 format.
 */
void flush_to_panel(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    const uint32_t w = lv_area_get_width(area);
    const uint32_t h = lv_area_get_height(area);
    lgfx::LGFX_Device& tft = *s_board.device;

    tft.startWrite();  // take the display for the whole transfer
    tft.setAddrWindow(area->x1, area->y1, w, h);  // tell the panel which rectangle comes next
    // rgb565_t tells LovyanGFX the pixels are in the ESP32's native byte order; it swaps them
    // into the order the panel wants. If colors look like noise, the order is wrong.
    tft.writePixels(reinterpret_cast<lgfx::rgb565_t*>(px_map), w * h);
    tft.endWrite();

    lv_display_flush_ready(disp);  // LVGL may now reuse the buffer for the next area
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
    if (s_board.device->getTouch(&x, &y)) {  // returns the number of touch points, 0 if not touched
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;  // LVGL keeps the last point for the release
    }
}

}  // namespace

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
    if (!board_display(&s_board) || !s_board.device->init()) {  // init() also lights the backlight
        return false;  // nothing has been registered with LVGL yet
    }
    s_board.device->setRotation(s_board.rotation);  // applies to drawing and touch
    s_board.device->setBrightness(s_board.full_brightness);
    if (s_board.calibrate_touch) {
        calibrate_touch(*s_board.device);  // before LVGL draws: it uses the whole screen
    }

    lv_display_t* disp = lv_display_create(s_board.width, s_board.height);
    if (disp == nullptr) {
        return false;
    }
    lv_display_set_flush_cb(disp, flush_to_panel);
    // Partial mode: LVGL renders a few rows at a time, so the buffer stays small.
    lv_display_set_buffers(disp, s_board.draw_buf, nullptr, s_board.draw_buf_bytes,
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
/** See hal.h. The clock is set from the internet by the HTTP client; before that it is 1970. */
bool hal_get_utc_time(uint32_t* utc) {
    const time_t now = time(nullptr);
    *utc = static_cast<uint32_t>(now);
    return now >= static_cast<time_t>(platform_cfg::kMinValidEpochS);
}

void hal_set_brightness(uint8_t percent) {
    if (s_board.device != nullptr) {
        s_board.device->setBrightness(static_cast<uint8_t>(percent * s_board.full_brightness / 100));
    }
}
