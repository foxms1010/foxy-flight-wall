// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file platform_config.h
 * @brief Hardware constants for the fake (test) platform.
 *
 * The values match the CYD (ESP32-2432S028R) in landscape, so the tests exercise the same
 * screen size as the first real target.
 */
#pragma once

#include <cstdint>  // int32_t, the type LVGL uses for coordinates

namespace platform_cfg {

/** Width of the headless test display, in pixels. */
constexpr int32_t kDisplayWidth = 320;

/** Height of the headless test display, in pixels. */
constexpr int32_t kDisplayHeight = 240;

/** Width of the large (800x480) screen that layout tests also build the card on. */
constexpr int32_t kLargeDisplayWidth = 800;

/** Height of the large screen. */
constexpr int32_t kLargeDisplayHeight = 480;

}  // namespace platform_cfg
