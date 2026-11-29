// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief Desktop simulator entry point: opens an SDL window and runs the app in it.
 *
 * Temporary home. The HAL refactor moves this file to src/platform/sim/, where main() will
 * only call app_setup() and app_loop().
 */
#include <lvgl.h>

#include <chrono>
#include <thread>

#include "app/ui.h"

/**
 * @brief Milliseconds since the first call, from the host's steady clock.
 *
 * LVGL calls this to drive its timers and animations. On the CYD this will be Arduino's
 * millis().
 *
 * @return Elapsed time in milliseconds. Wraps after about 49 days, as millis() does.
 */
static uint32_t tick_ms() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();  // set once, on the first call
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - start).count();
}

/**
 * @brief Starts LVGL with an SDL window and mouse, builds the UI, then runs LVGL forever.
 *
 * Order matters: the display must exist before ui_create() draws on it and before the
 * mouse attaches to it.
 *
 * @return Never returns. Closing the window exits the process from inside LVGL's SDL driver.
 */
int main() {
    lv_init();
    lv_tick_set_cb(tick_ms);

    lv_sdl_window_create(320, 240);  // TODO: use kDisplayWidth/kDisplayHeight from a sim platform_config.h
    ui_create();                     // builds the home screen on the active display
    lv_sdl_mouse_create();           // the mouse stands in for the touchscreen

    while (true) {
        lv_timer_handler();  // LVGL redraws and handles input here
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
