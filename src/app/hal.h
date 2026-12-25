// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file hal.h
 * @brief Hardware abstraction layer: everything the app needs from the platform.
 *
 * Free functions with one implementation per platform. Each build links exactly one,
 * chosen by build_src_filter in platformio.ini: sim (native), fake (test) or cyd (device).
 * App code calls hardware only through these functions.
 */
#pragma once

#include <cstdint>  // uint32_t

/**
 * @brief Milliseconds elapsed on a monotonic clock, used as LVGL's tick source.
 *
 * Counts from an arbitrary start (for example program start) and never goes backwards.
 * Every implementation must wrap to 0 after 2^32 ms (about 49.7 days), as Arduino's
 * millis() does, so code that compares ticks is tested against the same overflow.
 *
 * The app registers this function with lv_tick_set_cb(). The HAL never calls LVGL's tick
 * API itself.
 *
 * @return Elapsed time in milliseconds, modulo 2^32.
 */
uint32_t hal_get_tick_ms();

/**
 * @brief Blocks the caller for at least @p ms milliseconds.
 *
 * Called by the app's main loop between lv_timer_handler() calls. On the ESP32 this yields
 * to other FreeRTOS tasks (as delay() does), so Wi-Fi keeps running while the app sleeps.
 *
 * @param ms  Minimum time to block, in milliseconds. 0 returns promptly.
 */
void hal_sleep_ms(uint32_t ms);

/**
 * @brief Sets up the display and the pointer input, and registers both with LVGL.
 *
 * Must be called before any LVGL widget is created. Call it exactly once.
 *
 * Failure is all-or-nothing. If any step fails, the implementation undoes the steps that
 * succeeded and returns false, so the caller never sees a display without input or a
 * half-built device. The HAL only reports the failure. It does not log, retry, halt or exit,
 * because what to do next is different per platform: the simulator exits with an error
 * code, and the device can show an error on the serial port or restart. The app passes the
 * result up to the platform's entry point, which decides.
 *
 * @pre lv_init() has been called.
 * @post On true: a default display of platform_cfg::kDisplayWidth × kDisplayHeight exists,
 *       and a pointer input device is attached to it.
 * @post On false: no display or input device has been created. LVGL is in the same state
 *       as before the call, and the caller must not create widgets or call lv_timer_handler().
 *
 * @return True if both the display and the input device are ready, false otherwise.
 */
bool hal_init_display_and_input();

/**
 * @brief Reads the calendar clock.
 *
 * @param utc  Receives seconds since 1970-01-01 00:00 UTC.
 * @return False if the time isn't known yet (the ESP32 learns it over Wi-Fi).
 */
bool hal_get_utc_time(uint32_t* utc);

/**
 * @brief Sets the screen's brightness. Call after hal_init_display_and_input().
 *
 * @param percent  0 (off) to 100 (full). Platforms without a dimmable screen ignore it.
 */
void hal_set_brightness(uint8_t percent);
