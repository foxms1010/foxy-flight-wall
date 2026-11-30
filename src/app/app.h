// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.h
 * @brief The app's entry points. Every platform's main() or setup()/loop() calls only these.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

/** App-wide settings: loop timing, card rotation, list size. */
namespace app_cfg {

/**
 * Milliseconds app_loop() sleeps after each pass. Short enough that touches feel instant;
 * long enough that the CPU (and on the ESP32, the Wi-Fi task) gets time to itself.
 */
constexpr uint32_t kLoopSleepMs = 5;

/**
 * How long each flight card stays up before the next one, in ms. A tap skips ahead sooner.
 * Separate from how often flight data is fetched, which will get its own setting.
 */
constexpr uint32_t kCardIntervalMs = 3000;

/**
 * Most aircraft the app keeps at once. Each Flight is under 100 bytes, so the whole list is
 * a fixed block of a few KB, allocated once.
 */
constexpr size_t kMaxFlights = 100;

}  // namespace app_cfg

/**
 * @brief Starts LVGL, brings up the display and input through the HAL, and builds the UI.
 *
 * Loads the flight list (built-in demo data for now), keeps the aircraft in the air sorted
 * closest-first, and shows the closest one on a flight card. Call once, before app_loop().
 *
 * @post On true: LVGL reads time from hal_get_tick_ms() and the first flight card (or the
 *       "no flights" message) is on the display.
 * @post On false: the HAL could not start the display or input. Nothing was built, and the
 *       caller must not call app_loop(). What happens next (exit, restart, show an error) is
 *       up to the platform's entry point.
 *
 * @return True if the app is ready to run, false if the hardware failed to start.
 */
bool app_setup();

/**
 * @brief Runs one pass of the main loop: rotates the card if its time is up, lets LVGL redraw
 *        and handle input (a tap on the card shows the next one), then sleeps.
 *
 * Call repeatedly, forever, after app_setup() returned true.
 *
 * @pre app_setup() returned true.
 */
void app_loop();
