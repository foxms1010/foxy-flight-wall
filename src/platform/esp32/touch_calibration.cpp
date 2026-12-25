// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file touch_calibration.cpp
 * @brief Corner-tap calibration for resistive touch panels. See touch_calibration.h.
 */
#include "platform/esp32/touch_calibration.h"

#include <Arduino.h>  // millis(), delay()
#include <Preferences.h>

#include <cstddef>  // size_t
#include <cstdint>  // uint16_t, uint32_t

#include "app/strings.h"
#include "platform/esp32/esp32_config.h"

namespace {

/** Values in a touch calibration: a raw x and y for each of the four corners. */
constexpr size_t kCalibrationValues = 8;

/**
 * @brief Whether the screen is held down for kRecalibrateHoldMs, asking to calibrate again.
 *
 * @param tft  The display whose touch panel is read.
 * @return True if it was held the whole time.
 */
bool held_at_startup(lgfx::LGFX_Device& tft) {
    uint16_t x = 0;
    uint16_t y = 0;
    const uint32_t started = millis();
    while (millis() - started < platform_cfg::kRecalibrateHoldMs) {
        if (!tft.getTouchRaw(&x, &y)) {
            return false;  // not touched (or let go): the normal start, with no delay
        }
        delay(platform_cfg::kTouchPollMs);
    }
    return true;
}

}  // namespace

/**
 * @brief Applies the saved calibration, or asks for one. See touch_calibration.h.
 */
void calibrate_touch(lgfx::LGFX_Device& tft) {
    uint16_t values[kCalibrationValues] = {};
    Preferences nvs;
    nvs.begin(platform_cfg::kNvsNamespace, /*readOnly=*/false);
    const bool saved = nvs.getBytesLength(platform_cfg::kNvsTouchKey) == sizeof(values) &&
                       nvs.getBytes(platform_cfg::kNvsTouchKey, values, sizeof(values)) == sizeof(values);
    if (saved && !held_at_startup(tft)) {
        tft.setTouchCalibrate(values);
    } else {
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setTextDatum(lgfx::middle_center);
        tft.drawString(strings::kTouchCalibrate, tft.width() / 2, tft.height() / 2);
        uint16_t x = 0;
        uint16_t y = 0;
        while (tft.getTouchRaw(&x, &y)) {
            delay(platform_cfg::kTouchPollMs);  // wait for the finger to lift first
        }
        tft.calibrateTouch(values, TFT_WHITE, TFT_BLACK, platform_cfg::kCalibrationMarkSize);  // blocks
        nvs.putBytes(platform_cfg::kNvsTouchKey, values, sizeof(values));
        tft.fillScreen(TFT_BLACK);
    }
    nvs.end();
}
