// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests that the fake HAL keeps the contract in hal.h.
 *
 * The other suites trust the fake to behave like real hardware, so these tests pin down
 * that behavior: the clock, sleeping, all-or-nothing init and the pointer.
 */
#include <lvgl.h>
#include <unity.h>

#include <cstdint>  // UINT32_MAX

#include "app/hal.h"
#include "platform/fake/hal_fake.h"
#include "platform/fake/platform_config.h"

/**
 * @brief Runs before every test: resets the fake and starts LVGL, without creating a display.
 */
void setUp() {
    fake_hal_reset();
    lv_init();
    return;
}

/**
 * @brief Runs after every test: shuts LVGL down (freeing anything the fake created), then
 *        resets the fake.
 */
void tearDown() {
    lv_deinit();
    fake_hal_reset();
    return;
}

/**
 * @brief The clock starts at 0 and returns whatever the test sets.
 */
void test_tick_starts_at_zero_and_can_be_set() {
    TEST_ASSERT_EQUAL_UINT32(0, hal_get_tick_ms());

    fake_hal_set_tick_ms(1234);
    TEST_ASSERT_EQUAL_UINT32(1234, hal_get_tick_ms());
}

/**
 * @brief Sleeping advances the fake clock by exactly the time slept, and is recorded.
 */
void test_sleep_advances_clock() {
    fake_hal_set_tick_ms(100);

    hal_sleep_ms(5);
    hal_sleep_ms(10);

    TEST_ASSERT_EQUAL_UINT32(115, hal_get_tick_ms());
    TEST_ASSERT_EQUAL_UINT64(15, fake_hal_total_slept_ms());
}

/**
 * @brief The clock wraps to 0 after 2^32 ms, as hal.h requires of every implementation.
 */
void test_tick_wraps_like_millis() {
    fake_hal_set_tick_ms(UINT32_MAX);

    hal_sleep_ms(1);

    TEST_ASSERT_EQUAL_UINT32(0, hal_get_tick_ms());
}

/**
 * @brief A successful init creates a default display of the platform's size.
 */
void test_init_creates_display_of_platform_size() {
    TEST_ASSERT_TRUE(hal_init_display_and_input());

    lv_display_t* disp = lv_display_get_default();
    TEST_ASSERT_NOT_NULL(disp);
    TEST_ASSERT_EQUAL_INT32(platform_cfg::kDisplayWidth, lv_display_get_horizontal_resolution(disp));
    TEST_ASSERT_EQUAL_INT32(platform_cfg::kDisplayHeight, lv_display_get_vertical_resolution(disp));
    TEST_ASSERT_EQUAL_INT(1, fake_hal_init_call_count());
}

/**
 * @brief A successful init creates a pointer input device attached to that display.
 */
void test_init_creates_pointer_on_display() {
    TEST_ASSERT_TRUE(hal_init_display_and_input());

    lv_indev_t* indev = lv_indev_get_next(nullptr);  // nullptr asks for the first input device
    TEST_ASSERT_NOT_NULL(indev);
    TEST_ASSERT_EQUAL(LV_INDEV_TYPE_POINTER, lv_indev_get_type(indev));
    TEST_ASSERT_EQUAL_PTR(lv_display_get_default(), lv_indev_get_display(indev));
}

/**
 * @brief A failed init returns false and leaves no display or input device behind.
 */
void test_failed_init_creates_nothing() {
    fake_hal_set_init_fails(true);

    TEST_ASSERT_FALSE(hal_init_display_and_input());

    TEST_ASSERT_NULL(lv_display_get_default());
    TEST_ASSERT_NULL(lv_indev_get_next(nullptr));
    TEST_ASSERT_EQUAL_INT(1, fake_hal_init_call_count());  // failed calls still count
}

/**
 * @brief The pointer reports the position and pressed state the test sets.
 */
void test_pointer_reports_set_state() {
    TEST_ASSERT_TRUE(hal_init_display_and_input());
    lv_indev_t* indev = lv_indev_get_next(nullptr);
    TEST_ASSERT_NOT_NULL(indev);

    fake_hal_set_pointer(40, 50, true);
    lv_indev_read(indev);  // read now instead of waiting for LVGL's input timer

    lv_point_t point;
    lv_indev_get_point(indev, &point);
    TEST_ASSERT_EQUAL_INT32(40, point.x);
    TEST_ASSERT_EQUAL_INT32(50, point.y);
    TEST_ASSERT_EQUAL(LV_INDEV_STATE_PRESSED, lv_indev_get_state(indev));
}

/** Brightness is remembered so tests can check it. */
void test_brightness_is_recorded() {
    hal_set_brightness(40);

    TEST_ASSERT_EQUAL_INT(40, fake_hal_brightness_pct());
}

/**
 * @brief Test runner entry point. Each RUN_TEST call is wrapped in setUp() and tearDown().
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tick_starts_at_zero_and_can_be_set);
    RUN_TEST(test_sleep_advances_clock);
    RUN_TEST(test_tick_wraps_like_millis);
    RUN_TEST(test_init_creates_display_of_platform_size);
    RUN_TEST(test_init_creates_pointer_on_display);
    RUN_TEST(test_failed_init_creates_nothing);
    RUN_TEST(test_pointer_reports_set_state);
    RUN_TEST(test_brightness_is_recorded);
    return UNITY_END();
}
