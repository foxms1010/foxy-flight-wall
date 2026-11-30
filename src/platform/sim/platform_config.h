// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file platform_config.h
 * @brief Hardware constants for the desktop simulator platform.
 *
 * The window matches the CYD (ESP32-2432S028R) screen in landscape, so layouts look the same
 * in the simulator as on the first real target.
 */
#pragma once

#include <cstdint>  // int32_t, the type LVGL uses for coordinates

namespace platform_cfg {

    /** Width of the simulator window's drawing area, in pixels. */
    constexpr int32_t kDisplayWidth = 320;

    /** Height of the simulator window's drawing area, in pixels. */
    constexpr int32_t kDisplayHeight = 240;

}  // namespace platform_cfg
