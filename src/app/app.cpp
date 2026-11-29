// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.cpp
 * @brief Startup sequence and main loop, shared by every platform.
 *
 * Reaches hardware only through hal.h, so the same code runs in the simulator, in the
 * headless tests and on the device.
 */
#include "app/app.h"

#include <lvgl.h>

#include "app/hal.h"
#include "app/ui.h"

/**
 * @brief Starts LVGL, brings up the hardware through the HAL, and builds the home screen.
 *
 * Full contract in app.h. The order matters: LVGL must exist before the HAL registers a
 * display with it, and the display must exist before ui_create() draws on it.
 *
 * @return True if the app is ready to run, false if the HAL could not start the hardware.
 */
bool app_setup() {
    lv_init();
    lv_tick_set_cb(hal_get_tick_ms);  // LVGL's timers and animations now run on the HAL clock

    if (!hal_init_display_and_input()) {
        return false;  // hal.h: after a failed init, build nothing; the platform decides what's next
    }

    ui_create();  // builds the home screen on the display the HAL just created
    return true;
}

/**
 * @brief Runs one pass of the main loop: LVGL work, then a short sleep.
 *
 * Full contract in app.h.
 */
void app_loop() {
    lv_timer_handler();  // LVGL redraws, reads the pointer and fires events here
    // Sleeping through the HAL (not std::this_thread) is what lets the ESP32's Wi-Fi task run,
    // and what lets the fake clock advance in tests.
    hal_sleep_ms(app_cfg::kLoopSleepMs);
}
