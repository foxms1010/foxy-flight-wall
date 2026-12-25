// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file hal_fake.cpp
 * @brief hal.h for headless tests: a hand-driven clock, an in-memory display and a pointer
 *        whose state the test sets. Test controls are declared in hal_fake.h.
 */
#include "app/hal.h"

#include <lvgl.h>

#include <cstddef>  // size_t
#include <cstdint>  // int32_t, uint8_t, uint32_t, uint64_t

#include "platform/fake/hal_fake.h"
#include "platform/fake/platform_config.h"

namespace {

/** Display lines held by the partial draw buffer. Small, like on the CYD, which has no PSRAM. */
constexpr int32_t kDrawBufLines = 10;

/** Worst-case bytes per pixel (32-bit color), so the buffer fits any LVGL color depth. */
constexpr int32_t kMaxBytesPerPixel = 4;

/** Alignment LVGL requires for draw buffers. 64 covers every LV_DRAW_BUF_ALIGN setting. */
constexpr size_t kDrawBufAlign = 64;

uint32_t s_tick_ms = 0;          ///< What hal_get_tick_ms() returns.
uint64_t s_total_slept_ms = 0;   ///< Sum of every hal_sleep_ms() argument.
bool s_init_fails = false;       ///< When true, init fails without creating anything.
int s_brightness_pct = -1;      ///< Last hal_set_brightness(), or -1.
uint32_t s_utc = 0;             ///< From fake_hal_set_utc(); 0 is unknown.
int s_init_calls = 0;            ///< hal_init_display_and_input() calls since the last reset.
lv_point_t s_pointer{0, 0};      ///< Position the pointer reports.
bool s_pointer_pressed = false;  ///< Pressed state the pointer reports.

/** Memory LVGL renders into. Never shown anywhere; it only lets rendering run in tests. */
alignas(kDrawBufAlign) uint8_t s_draw_buf[platform_cfg::kDisplayWidth * kDrawBufLines * kMaxBytesPerPixel];

/**
 * @brief Display flush callback that discards the pixels.
 *
 * LVGL calls this when part of the screen has been rendered. A real HAL would send the
 * pixels to the panel; the fake only tells LVGL it's done, so rendering can continue.
 *
 * @param disp    Display being flushed.
 * @param area    Screen area the pixels belong to (unused).
 * @param px_map  Rendered pixels (unused).
 */
void flush_discard(lv_display_t* disp, const lv_area_t* /*area*/, uint8_t* /*px_map*/) {
    lv_display_flush_ready(disp);
}

/**
 * @brief Pointer read callback that reports the state set by fake_hal_set_pointer().
 *
 * @param indev  Input device being read (unused).
 * @param data   Filled with the current position and pressed state.
 */
void read_pointer(lv_indev_t* /*indev*/, lv_indev_data_t* data) {
    data->point = s_pointer;
    data->state = s_pointer_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// hal.h
// ---------------------------------------------------------------------------------------------

/**
 * @brief Returns the fake clock, which moves only via fake_hal_set_tick_ms() or hal_sleep_ms().
 *
 * @return Current fake time, in milliseconds.
 */
uint32_t hal_get_tick_ms() {
    return s_tick_ms;
}

/**
 * @brief Advances the fake clock by @p ms instead of blocking, so tests run instantly.
 *
 * The clock wraps at 2^32 like millis(), because s_tick_ms is a uint32_t.
 *
 * @param ms  Time to "sleep", in milliseconds.
 */
void hal_sleep_ms(uint32_t ms) {
    s_tick_ms += ms;  // unsigned overflow wraps to 0, which is exactly the contract
    s_total_slept_ms += ms;
}

/**
 * @brief Creates a headless display and a pointer device, unless set to fail.
 *
 * Follows the all-or-nothing contract in hal.h: if the pointer can't be created, the
 * display is deleted again before returning false.
 *
 * @return True if both were created, false if set to fail or LVGL ran out of memory.
 */
bool hal_init_display_and_input() {
    ++s_init_calls;
    if (s_init_fails) {
        return false;  // simulated hardware failure: nothing has been created yet
    }

    lv_display_t* disp = lv_display_create(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
    if (disp == nullptr) {
        return false;
    }
    lv_display_set_flush_cb(disp, flush_discard);
    // Partial mode renders a few lines at a time into s_draw_buf, as the CYD will.
    lv_display_set_buffers(disp, s_draw_buf, nullptr, sizeof(s_draw_buf),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* indev = lv_indev_create();
    if (indev == nullptr) {
        lv_display_delete(disp);  // undo the display so the caller sees nothing half-built
        return false;
    }
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, read_pointer);
    lv_indev_set_display(indev, disp);
    return true;
}

// ---------------------------------------------------------------------------------------------
// hal_fake.h (test controls; documented in the header)
// ---------------------------------------------------------------------------------------------

void fake_hal_reset() {
    s_tick_ms = 0;
    s_total_slept_ms = 0;
    s_init_fails = false;
    s_init_calls = 0;
    s_brightness_pct = -1;
    s_utc = 0;
    s_pointer = {0, 0};
    s_pointer_pressed = false;
}

void fake_hal_set_tick_ms(uint32_t ms) {
    s_tick_ms = ms;
}

void fake_hal_set_init_fails(bool fail) {
    s_init_fails = fail;
}

int fake_hal_init_call_count() {
    return s_init_calls;
}

uint64_t fake_hal_total_slept_ms() {
    return s_total_slept_ms;
}

void fake_hal_set_pointer(int32_t x, int32_t y, bool pressed) {
    s_pointer = {x, y};
    s_pointer_pressed = pressed;
}

/** Records the brightness for fake_hal_brightness_pct(). */
void hal_set_brightness(uint8_t percent) { s_brightness_pct = percent; }

/** See hal.h: unknown until a test sets it. */
bool hal_get_utc_time(uint32_t* utc) {
    *utc = s_utc;
    return s_utc != 0;
}

/** See hal_fake.h. */
void fake_hal_set_utc(uint32_t utc) { s_utc = utc; }

int fake_hal_brightness_pct() { return s_brightness_pct; }
