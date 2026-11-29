// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.h
 * @brief The app's entry points. Every platform's main() or setup()/loop() calls only these.
 */
#pragma once

#include <cstdint>  // uint32_t

/** Timing settings for the app's main loop. */
namespace app_cfg {

/**
 * Milliseconds app_loop() sleeps after each pass. Short enough that touches feel instant;
 * long enough that the CPU (and on the ESP32, the Wi-Fi task) gets time to itself.
 */
constexpr uint32_t kLoopSleepMs = 5;

}  // namespace app_cfg

/**
 * @brief Starts LVGL, brings up the display and input through the HAL, and builds the UI.
 *
 * Call once, before app_loop().
 *
 * @post On true: LVGL reads time from hal_get_tick_ms() and the home screen is on the display.
 * @post On false: the HAL could not start the display or input. Nothing was built, and the
 *       caller must not call app_loop(). What happens next (exit, restart, show an error) is
 *       up to the platform's entry point.
 *
 * @return True if the app is ready to run, false if the hardware failed to start.
 */
bool app_setup();

/**
 * @brief Runs one pass of the main loop: lets LVGL redraw and handle input, then sleeps.
 *
 * Call repeatedly, forever, after app_setup() returned true.
 *
 * @pre app_setup() returned true.
 */
void app_loop();
