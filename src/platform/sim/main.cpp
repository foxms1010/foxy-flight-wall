// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief Desktop simulator entry point. Only starts the app and runs its loop.
 *
 * Everything hardware-specific lives in hal_sim.cpp, and everything else in src/app/.
 */
#include "app/app.h"

/**
 * @brief Starts the app, then runs its main loop until the window is closed.
 *
 * @return 1 if the app could not start (the HAL couldn't open the window or the mouse).
 *         Otherwise never returns: closing the window exits the process from inside LVGL's
 *         SDL driver.
 */
int main() {
    if (!app_setup()) {
        return 1;  // app.h: false means the HAL failed and nothing was built, so don't loop
    }

    while (true) {
        app_loop();
    }
}
