// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the home screen built by ui_create().
 *
 * Runs headless: each test gets a fresh LVGL instance and a display with no window behind it.
 */
#include <lvgl.h>
#include <unity.h>

#include <cstddef>  // size_t
#include <cstdio>   // snprintf

#include "app/strings.h"
#include "app/ui.h"
#include "platform/fake/platform_config.h"

/** Widgets built by setUp() for the test that is currently running. */
static UiHandles g_ui;

/**
 * @brief Formats the button text expected after a given number of taps.
 *
 * @param out   Buffer that receives the text.
 * @param size  Size of @p out in bytes.
 * @param taps  Tap count to put into strings::kTappedWithCount.
 */
static void format_tapped_text(char* out, size_t size, int taps) {
    snprintf(out, size, strings::kTappedWithCount, taps);
    return;
}

/**
 * @brief Simulates a finger tap on a widget.
 *
 * Sends LV_EVENT_CLICKED straight to the widget, the same event LVGL raises after a real
 * press and release.
 *
 * @param obj  Widget to tap.
 */
static void tap(lv_obj_t* obj) {
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);  // the last argument is event data; there is none here
    return;
}

/**
 * @brief Runs before every test: starts LVGL, creates a headless display and builds the UI.
 */
void setUp() {
    lv_init();
    lv_display_create(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
    g_ui = ui_create();
    return;
}

/**
 * @brief Runs after every test: shuts LVGL down, which frees every widget.
 */
void tearDown() {
    lv_deinit();
    g_ui = UiHandles{};  // drop the stale handles so no later test can use them by mistake
    return;
}

/**
 * @brief The button exists, its label is its child, and it shows strings::kTapMe.
 */
void test_ui_button_exists_with_label() {
    TEST_ASSERT_NOT_NULL(g_ui.button);
    TEST_ASSERT_NOT_NULL(g_ui.button_label);
    TEST_ASSERT_EQUAL_PTR(g_ui.button, lv_obj_get_parent(g_ui.button_label));
    TEST_ASSERT_EQUAL_STRING(strings::kTapMe, lv_label_get_text(g_ui.button_label));
}

/**
 * @brief One tap changes the button text to the tapped format with a count of 1.
 */
void test_ui_tap_updates_label_with_count() {
    TEST_ASSERT_NOT_NULL(g_ui.button);  // check before tapping, so a missing widget fails cleanly

    tap(g_ui.button);

    char expected[32];
    format_tapped_text(expected, sizeof(expected), 1);
    TEST_ASSERT_EQUAL_STRING(expected, lv_label_get_text(g_ui.button_label));
}

/**
 * @brief Building the UI again resets the tap count, so the next tap shows 1 again.
 *
 * Guards against hidden state (such as a static counter) carrying over between screens.
 */
void test_ui_create_resets_tap_count() {
    TEST_ASSERT_NOT_NULL(g_ui.button);
    tap(g_ui.button);

    lv_obj_clean(lv_screen_active());  // delete the first screen's widgets
    g_ui = ui_create();
    TEST_ASSERT_NOT_NULL(g_ui.button);
    tap(g_ui.button);

    char expected[32];
    format_tapped_text(expected, sizeof(expected), 1);
    TEST_ASSERT_EQUAL_STRING(expected, lv_label_get_text(g_ui.button_label));
}

/**
 * @brief Test runner entry point. Each RUN_TEST call is wrapped in setUp() and tearDown().
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_ui_button_exists_with_label);
    RUN_TEST(test_ui_tap_updates_label_with_count);
    RUN_TEST(test_ui_create_resets_tap_count);
    return UNITY_END();
}
