// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

#include "ui.h"
#include "app/strings.h"

namespace {
    int s_taps = 0;  ///< Number of times the demo button has been tapped. Reset by ui_create().
}

static void on_tap(lv_event_t* e) {
    // Get label from button that was tapped. The label is passed as user data when the callback is registered.
    auto* label = static_cast<lv_obj_t*>(lv_event_get_user_data(e));

    // Update the label text with the new tap count. The count is stored in a static variable so it persists across calls.
    lv_label_set_text_fmt(label, strings::kTappedWithCount, ++s_taps);
}

/**
 * @brief Placeholder that creates nothing yet.
 *
 * TDD "red" step: returns empty handles so the tests compile, run and fail on their
 * assertions. Replace this with the real UI code to make them pass.
 *
 * @return Handles that are all nullptr.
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
