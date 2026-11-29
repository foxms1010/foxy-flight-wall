// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file ui.h
 * @brief Builds the app's screens with LVGL. Hardware-independent.
 */
#pragma once

#include <lvgl.h>

namespace ui_constants {
    constexpr int32_t kTitleYOffset = -30;  ///< Vertical offset of the title from the screen center, in pixels.
    constexpr int32_t kTitleXOffset = 0;  ///< Horizontal offset of the title from the screen center, in pixels.
    constexpr int32_t kButtonYOffset = 30;  ///< Vertical offset of the demo button from the screen center, in pixels.
    constexpr int32_t kButtonXOffset = 0;  ///< Horizontal offset of the demo button from the screen center, in pixels.
}

/**
 * @brief Handles to the widgets that ui_create() builds.
 *
 * Returned instead of kept in globals, so callers and tests reach widgets directly and no
 * stale pointers outlive the screen. The handles stay valid until the screen is cleaned or
 * LVGL is deinitialized.
 */
struct UiHandles {
    lv_obj_t* title;         ///< Title label at the top of the screen.
    lv_obj_t* button;        ///< The tappable demo button.
    lv_obj_t* button_label;  ///< Text label inside @ref button.
};

/**
 * @brief Builds the home screen on the active display and resets the UI state.
 *
 * @pre lv_init() has been called and a default display exists.
 * @post The tap count is 0, so calling this again starts over.
 * @return Handles to the created widgets.
 */
UiHandles ui_create();
