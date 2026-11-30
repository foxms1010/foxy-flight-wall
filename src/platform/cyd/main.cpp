// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief CYD entry point. Only starts the app and runs its loop.
 *
 * There is no main() here: on the ESP32, the Arduino core owns the real entry point. It
 * calls setup() once, then loop() forever. Everything hardware-specific lives in hal_cyd.cpp,
 * and everything else in src/app/.
 */
#include <Arduino.h>  // Serial, delay()

#include "app/app.h"
#include "platform/cyd/platform_config.h"

/** Retry interval while halted after a failed start, in milliseconds. */
constexpr uint32_t kHaltDelayMs = 1000;

/**
 * @brief Called once by the Arduino core after boot: opens the serial port and starts the app.
 *
 * If the app can't start, prints a message to the serial monitor and halts. A microcontroller
 * has nowhere to return an exit code to, so halting with a message is the equivalent of the
 * simulator's `return 1`.
 */
void setup() {
    Serial.begin(platform_cfg::kSerialBaud);

    if (!app_setup()) {
        // app.h: false means the HAL failed and nothing was built, so loop() must not run app_loop().
        Serial.println("app_setup() failed: display or touch did not start");
        while (true) {
            delay(kHaltDelayMs);  // delay() (not an empty loop) keeps the watchdog and other tasks happy
        }
    }
}

/**
 * @brief Called over and over by the Arduino core after setup(): runs one pass of the app.
 */
void loop() {
    app_loop();
}
