// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file hal_sim.cpp
 * @brief hal.h for the desktop simulator: an SDL window as the display, the mouse as the
 *        touchscreen, and the host's steady clock.
 */
#include "app/hal.h"

#include <lvgl.h>

#include <chrono>
#include <cstdint>  // uint32_t
#include <cstdlib>  // getenv, strtoul
#include <ctime>    // time
#include <thread>

#include "platform/sim/platform_config.h"

/**
 * @brief Milliseconds since the first call, from the host's steady clock.
 *
 * std::chrono::steady_clock never goes backwards, unlike the wall clock. Casting the count to
 * uint32_t wraps it at 2^32 ms, as hal.h requires.
 *
 * @return Elapsed time in milliseconds, modulo 2^32.
 */
uint32_t hal_get_tick_ms() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();  // set once, on the first call
    return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now() - start).count());
}

/**
 * @brief Blocks the calling thread for at least @p ms milliseconds.
 *
 * The OS may wake the thread a little late, never early, which meets the "at least" in hal.h.
 *
 * @param ms  Minimum time to block, in milliseconds.
 */
void hal_sleep_ms(uint32_t ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

/**
 * @brief Opens the SDL window as LVGL's display and attaches the mouse to it as a pointer.
 *
 * LVGL's SDL driver allocates the draw buffers, copies rendered pixels to the window and
 * reads the mouse, so this only creates the two devices. Follows the all-or-nothing contract
 * in hal.h: if the mouse can't be created, the window is deleted again before returning false.
 *
 * @return True if the window and mouse are ready, false if SDL could not create either.
 */
bool hal_init_display_and_input() {
    lv_display_t* disp = lv_sdl_window_create(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
    if (disp == nullptr) {
        return false;  // no window: nothing else has been created yet
    }

    // The mouse stands in for the touchscreen. It attaches to the default display, which is
    // the window just created.
    lv_indev_t* mouse = lv_sdl_mouse_create();
    if (mouse == nullptr) {
        lv_display_delete(disp);  // undo the window so the caller sees nothing half-built
        return false;
    }
    return true;
}

/** A desktop window has no backlight to dim. */
void hal_set_brightness(uint8_t /*percent*/) {}

/**
 * @brief See hal.h. Set FLIGHTWALL_SIM_UTC (seconds since 1970) to try another date.
 */
bool hal_get_utc_time(uint32_t* utc) {
    const char* pretend = std::getenv("FLIGHTWALL_SIM_UTC");
    *utc = pretend != nullptr ? static_cast<uint32_t>(std::strtoul(pretend, nullptr, 10))
                              : static_cast<uint32_t>(std::time(nullptr));
    return true;
}
