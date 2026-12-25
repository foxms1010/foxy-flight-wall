// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file board_display.h
 * @brief What each ESP32 board tells the shared HAL (lgfx_hal.cpp) about its screen.
 *
 * Each board folder has one board_display.cpp that describes its display, backlight and touch
 * hardware to LovyanGFX and implements board_display(). Everything else about hal.h is the
 * same on every board and lives in lgfx_hal.cpp.
 */
#pragma once

#define LGFX_USE_V1  // select LovyanGFX's current (v1) API; must come before the include
#include <LovyanGFX.hpp>

#include <cstddef>  // size_t
#include <cstdint>  // int32_t, uint8_t

/** A board's screen, as the shared HAL needs it. */
struct BoardDisplay {
    lgfx::LGFX_Device* device;  ///< Display, backlight and touch. Not yet initialised.
    int32_t width;              ///< Width in pixels, after rotation.
    int32_t height;             ///< Height in pixels, after rotation.
    uint8_t rotation;           ///< LovyanGFX rotation that gives that width and height.
    uint8_t full_brightness;    ///< Backlight level (0 to 255) that counts as 100%.
    uint8_t* draw_buf;          ///< Memory LVGL renders into, a few lines at a time (RGB565).
    size_t draw_buf_bytes;      ///< Size of draw_buf.
    bool calibrate_touch;       ///< True for resistive touch, which needs calibration.
};

/**
 * @brief Describes this board's screen. Implemented once per board.
 *
 * @param out  Filled in on success.
 * @return False if the board lacks something the display needs (such as PSRAM); the reason is
 *         printed to the serial port.
 */
bool board_display(BoardDisplay* out);
