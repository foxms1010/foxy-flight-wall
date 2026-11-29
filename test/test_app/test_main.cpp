// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for app_setup() and app_loop(), run against the fake HAL.
 *
 * These check the startup sequence and the main loop from the outside: what exists on screen
 * after setup, how a HAL failure is passed up, and that the loop drives LVGL with the HAL's
 * clock and pointer.
 */
#include <lvgl.h>
#include <unity.h>

#include <cstdint>  // uint32_t
#include <cstdio>   // snprintf

#include "app/app.h"
#include "app/strings.h"
#include "platform/fake/hal_fake.h"

/**
 * Loop passes per step of a simulated tap. LVGL reads input and redraws every
 * LV_DEF_REFR_PERIOD ms, so this covers three of those periods of fake time: enough for
 * LVGL to see each pointer change, whatever kLoopSleepMs is set to.
 */
constexpr int kLoopsPerPhase = static_cast<int>((3 * LV_DEF_REFR_PERIOD) / app_cfg::kLoopSleepMs + 1);

/**
 * @brief Runs before every test: puts the fake HAL back to its starting state.
 *
 * Does not call lv_init(), because app_setup() owns that.
 */
void setUp() {
    fake_hal_reset();
    return;
}

/**
 * @brief Runs after every test: shuts LVGL down (a no-op if it never started) and resets the
 *        fake.
 */
void tearDown() {
    lv_deinit();
    fake_hal_reset();
    return;
}

/**
 * @brief Runs app_loop() a number of times. Each pass advances the fake clock by one sleep.
 *
 * @param count  Number of loop passes.
 */
static void run_loops(int count) {
    for (int i = 0; i < count; ++i) {
        app_loop();
    }
    return;
}

/**
 * @brief Finds the first button on the active screen.
 *
 * The app doesn't hand out widget handles, so the test looks the button up the way a user
 * would find it: by what it is, not where it's stored.
 *
 * @return The button, or nullptr if the screen has none.
 */
static lv_obj_t* find_button() {
    lv_obj_t* screen = lv_screen_active();
    const uint32_t count = lv_obj_get_child_count(screen);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t* child = lv_obj_get_child(screen, static_cast<int32_t>(i));
        if (lv_obj_check_type(child, &lv_button_class)) {
            return child;
        }
    }
    return nullptr;
}

/**
 * @brief Successful setup returns true and puts the home screen on a display.
 */
void test_setup_succeeds_and_builds_ui() {
    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_NOT_NULL(lv_display_get_default());
    TEST_ASSERT_NOT_NULL(find_button());
}

/**
 * @brief Setup initializes the display and input exactly once, as hal.h requires.
 */
void test_setup_initializes_hal_once() {
    app_setup();

    TEST_ASSERT_EQUAL_INT(1, fake_hal_init_call_count());
}

/**
 * @brief If the HAL fails, setup returns false and builds nothing.
 *
 * hal.h says the caller must not create widgets after a failed init, so there must be no
 * display at all, and therefore no screen to put widgets on.
 */
void test_setup_returns_false_when_hal_fails() {
    fake_hal_set_init_fails(true);

    TEST_ASSERT_FALSE(app_setup());

    TEST_ASSERT_NULL(lv_display_get_default());
}

/**
 * @brief Setup makes LVGL read time from the HAL clock.
 */
void test_setup_registers_hal_tick() {
    TEST_ASSERT_TRUE(app_setup());

    fake_hal_set_tick_ms(5000);

    TEST_ASSERT_EQUAL_UINT32(5000, lv_tick_get());
}

/**
 * @brief Each loop pass sleeps for the configured period, through the HAL.
 */
void test_loop_sleeps_for_loop_period() {
    TEST_ASSERT_TRUE(app_setup());

    app_loop();

    TEST_ASSERT_EQUAL_UINT64(app_cfg::kLoopSleepMs, fake_hal_total_slept_ms());
}

/**
 * @brief End to end: pressing and releasing the pointer on the button updates its label.
 *
 * Exercises the whole path a real tap takes: HAL pointer, LVGL's input timer (driven by the
 * HAL clock through app_loop()), the click event and the UI's handler.
 */
void test_loop_turns_pointer_press_into_tap() {
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);  // first render, so the button has its final position

    lv_obj_t* button = find_button();
    TEST_ASSERT_NOT_NULL(button);
    lv_area_t area;
    lv_obj_get_coords(button, &area);
    const int32_t x = (area.x1 + area.x2) / 2;  // center of the button
    const int32_t y = (area.y1 + area.y2) / 2;

    fake_hal_set_pointer(x, y, true);   // finger down
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer(x, y, false);  // finger up: LVGL sends LV_EVENT_CLICKED
    run_loops(kLoopsPerPhase);

    char expected[32];
    snprintf(expected, sizeof(expected), strings::kTappedWithCount, 1);
    lv_obj_t* label = lv_obj_get_child(button, 0);  // the button's only child is its label
    TEST_ASSERT_EQUAL_STRING(expected, lv_label_get_text(label));
}

/**
 * @brief Test runner entry point. Each RUN_TEST call is wrapped in setUp() and tearDown().
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_setup_succeeds_and_builds_ui);
    RUN_TEST(test_setup_initializes_hal_once);
    RUN_TEST(test_setup_returns_false_when_hal_fails);
    RUN_TEST(test_setup_registers_hal_tick);
    RUN_TEST(test_loop_sleeps_for_loop_period);
    RUN_TEST(test_loop_turns_pointer_press_into_tap);
    return UNITY_END();
}
