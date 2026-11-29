// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file ui.cpp
 * @brief Home screen implementation: widget layout and the demo button's tap counter.
 */
#include "ui.h"
#include "app/strings.h"

namespace {
    int s_taps = 0;  ///< Number of times the demo button has been tapped. Reset by ui_create().

    /**
     * @brief Click handler for the demo button: counts the tap and shows the new total.
     *
     * Registered by ui_create() for LV_EVENT_CLICKED. Increments @c s_taps and writes it
     * into the button's label using strings::kTappedWithCount.
     *
     * @param e  LVGL event. Its user data is the button's label (@c lv_obj_t*), set when
     *           the callback was registered.
     */
    void on_tap(lv_event_t* e) {
        // Get label from button that was tapped. The label is passed as user data when the callback is registered.
        auto* label = static_cast<lv_obj_t*>(lv_event_get_user_data(e));

        // Update the label text with the new tap count. s_taps lives at file scope, so it persists across calls.
        lv_label_set_text_fmt(label, strings::kTappedWithCount, ++s_taps);
    }
}

/** Layout offsets for the home screen widgets, relative to the screen center. */
namespace ui_constants {
    constexpr int32_t kTitleYOffset = -30;  ///< Vertical offset of the title from the screen center, in pixels.
    constexpr int32_t kTitleXOffset = 0;  ///< Horizontal offset of the title from the screen center, in pixels.
    constexpr int32_t kButtonYOffset = 30;  ///< Vertical offset of the demo button from the screen center, in pixels.
    constexpr int32_t kButtonXOffset = 0;  ///< Horizontal offset of the demo button from the screen center, in pixels.
}

/**
 * @brief Builds the home screen on the active display and resets the UI state.
 *
 * Creates a title label and a demo button whose label shows the tap count. Resets the tap
 * count to 0 first, so calling this again (for example after lv_obj_clean()) starts over.
 *
 * @pre lv_init() has been called and a default display exists.
 * @post The tap count is 0, and the button shows strings::kTapMe.
 * @return Handles to the title, the button and the button's label.
 */
UiHandles ui_create() {
    UiHandles handles{};

    // reset tap count
    s_taps = 0;

    // Create the title label and center it with the configured offsets.
    lv_obj_t* title = lv_label_create(lv_screen_active());
    lv_label_set_text(title, strings::kHello);
    lv_obj_align(title, LV_ALIGN_CENTER, ui_constants::kTitleXOffset, ui_constants::kTitleYOffset);

    // Create the demo button and its label, center it with the configured offsets, and
    // register the tap callback.
    lv_obj_t* button = lv_button_create(lv_screen_active());
    lv_obj_align(button, LV_ALIGN_CENTER, ui_constants::kButtonXOffset, ui_constants::kButtonYOffset);
    lv_obj_t* button_label = lv_label_create(button);
    lv_label_set_text(button_label, strings::kTapMe);
    lv_obj_add_event_cb(button, on_tap, LV_EVENT_CLICKED, button_label);

    // Return the handles to the created widgets.
    handles.title = title;
    handles.button = button;
    handles.button_label = button_label;

    return handles;
}
