// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file platform_config.h
 * @brief Hardware constants for the desktop simulator platform.
 *
 * The window matches the CYD (ESP32-2432S028R) screen in landscape, so layouts look the same
 * in the simulator as on the first real target. Building the native_800x480 env defines
 * FLIGHTWALL_SIM_LARGE, which gives the window the larger display's size instead.
 */
#pragma once

#include <cstdint>  // int32_t, the type LVGL uses for coordinates

namespace platform_cfg {

#ifdef FLIGHTWALL_SIM_LARGE
    /** Width of the simulator window's drawing area, in pixels (large display). */
    constexpr int32_t kDisplayWidth = 800;

    /** Height of the simulator window's drawing area, in pixels (large display). */
    constexpr int32_t kDisplayHeight = 480;
#else
    /** Width of the simulator window's drawing area, in pixels. */
    constexpr int32_t kDisplayWidth = 320;

    /** Height of the simulator window's drawing area, in pixels. */
    constexpr int32_t kDisplayHeight = 240;
#endif

/** Where the simulator keeps its settings (in the folder it is run from). */
constexpr const char* kSettingsFile = "sim_settings.bin";

/** Where it keeps entries edited on screen. */
constexpr const char* kBookFile = "sim_book.bin";

}  // namespace platform_cfg
