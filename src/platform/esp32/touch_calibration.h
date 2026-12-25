// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file touch_calibration.h
 * @brief Corner-tap calibration for resistive touch panels, saved in flash.
 */
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

/**
 * @brief Teaches the touch controller where the screen's corners are.
 *
 * Resistive panels differ in which way their readings run, and in their range, so the values in
 * platform_config.h can put taps in the wrong place. The first start asks the user to tap the
 * four corners and saves the readings in flash; later starts reuse them, unless the screen is
 * held while the board starts. Blocks while the user taps.
 *
 * @param tft  An initialised, rotated display with a touch controller.
 */
void calibrate_touch(lgfx::LGFX_Device& tft);
