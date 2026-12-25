// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file hal_fake.h
 * @brief Test-only controls for the fake HAL (src/platform/fake/hal_fake.cpp).
 *
 * The fake implements hal.h for headless tests: its clock only moves when a test (or
 * hal_sleep_ms()) moves it, its display renders into memory, and its pointer reports
 * whatever the test sets. These functions exist only in the test build. App code must never
 * include this header.
 */
#pragma once

#include <cstdint>  // int32_t, uint32_t

/**
 * @brief Puts the fake back in its starting state: clock 0, init succeeds, no calls counted,
 *        pointer released at (0, 0).
 *
 * Does not touch LVGL. Call lv_deinit() first in tearDown(), which frees the display and
 * input device the fake created, then call this.
 */
void fake_hal_reset();

/**
 * @brief Sets the value hal_get_tick_ms() returns.
 *
 * @param ms  New clock value, in milliseconds.
 */
void fake_hal_set_tick_ms(uint32_t ms);

/**
 * @brief Makes the next hal_init_display_and_input() calls fail (or succeed again).
 *
 * @param fail  True to make init return false without creating anything.
 */
void fake_hal_set_init_fails(bool fail);

/**
 * @brief Number of times hal_init_display_and_input() has been called since the last reset.
 *
 * @return Call count, including failed calls.
 */
int fake_hal_init_call_count();

/**
 * @brief Total milliseconds passed to hal_sleep_ms() since the last reset.
 *
 * @return Sum of every @c ms argument, without wrapping.
 */
uint64_t fake_hal_total_slept_ms();

/**
 * @brief The last brightness set, in percent, or -1 if none since the reset.
 *
 * @return Percent.
 */
int fake_hal_brightness_pct();

/** Sets the calendar clock (seconds since 1970, UTC); 0 means unknown. */
void fake_hal_set_utc(uint32_t utc);

/**
 * @brief Sets what the fake pointer reports on its next read.
 *
 * LVGL reads the pointer on its own timer, or immediately via lv_indev_read().
 *
 * @param x        Horizontal position, in display pixels.
 * @param y        Vertical position, in display pixels.
 * @param pressed  True while the finger (or mouse button) is down.
 */
void fake_hal_set_pointer(int32_t x, int32_t y, bool pressed);
