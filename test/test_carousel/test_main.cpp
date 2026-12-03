// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the card carousel: timed advance, tap to advance, wrap-around.
 *
 * Time is passed in explicitly, so each test can step to the exact millisecond that matters.
 */
#include <unity.h>

#include <cstdint>  // uint32_t, UINT32_MAX

#include "app/carousel.h"

/** Card interval used in these tests. The app's real value lives in app_cfg. */
constexpr uint32_t kInterval = 3000;

/** An arbitrary start time, so tests don't accidentally rely on starting at 0. */
constexpr uint32_t kStart = 1000;

static Carousel g_c;  ///< Carousel under test, reset by setUp() with 3 cards.

void setUp() {
    carousel_reset(g_c, 3, kInterval, kStart);
}

void tearDown() {}

/**
 * @brief A fresh carousel shows the first card.
 */
void test_starts_at_first_card() {
    TEST_ASSERT_EQUAL_size_t(3, g_c.count);
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);
}

/**
 * @brief Nothing changes until the full interval has passed: 1 ms early is still too early.
 */
void test_holds_until_interval() {
    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + kInterval - 1));
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);
}

/**
 * @brief At exactly the interval, the next card shows.
 */
void test_advances_at_interval() {
    TEST_ASSERT_TRUE(carousel_update(g_c, kStart + kInterval));
    TEST_ASSERT_EQUAL_size_t(1, g_c.index);
}

/**
 * @brief Each card gets its own full interval, measured from when it appeared.
 */
void test_interval_restarts_per_card() {
    carousel_update(g_c, kStart + kInterval);  // -> card 1

    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + 2 * kInterval - 1));
    TEST_ASSERT_TRUE(carousel_update(g_c, kStart + 2 * kInterval));
    TEST_ASSERT_EQUAL_size_t(2, g_c.index);
}

/**
 * @brief After the last card comes the first again.
 */
void test_wraps_to_first() {
    carousel_update(g_c, kStart + kInterval);      // -> 1
    carousel_update(g_c, kStart + 2 * kInterval);  // -> 2
    TEST_ASSERT_TRUE(carousel_update(g_c, kStart + 3 * kInterval));
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);
}

/**
 * @brief A tap advances immediately, without waiting for the interval.
 */
void test_tap_advances_immediately() {
    TEST_ASSERT_TRUE(carousel_next(g_c, kStart + 10));
    TEST_ASSERT_EQUAL_size_t(1, g_c.index);
}

/**
 * @brief After a tap, the new card gets a full interval before advancing on its own.
 */
void test_tap_restarts_timer() {
    const uint32_t tap_time = kStart + kInterval - 100;  // just before it would have advanced
    carousel_next(g_c, tap_time);                         // -> card 1

    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + kInterval));  // old deadline: no change
    TEST_ASSERT_TRUE(carousel_update(g_c, tap_time + kInterval));  // new deadline
    TEST_ASSERT_EQUAL_size_t(2, g_c.index);
}

/**
 * @brief With one card (or none), there's nothing to rotate to.
 */
void test_single_or_empty_never_advances() {
    carousel_reset(g_c, 1, kInterval, kStart);
    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + 10 * kInterval));
    TEST_ASSERT_FALSE(carousel_next(g_c, kStart));
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);

    carousel_reset(g_c, 0, kInterval, kStart);
    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + 10 * kInterval));
    TEST_ASSERT_FALSE(carousel_next(g_c, kStart));
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);
}

/**
 * @brief Timing still works when the 32-bit millisecond clock wraps around to 0.
 */
void test_survives_clock_wrap() {
    const uint32_t near_wrap = UINT32_MAX - 1000;  // 1 s before the clock wraps
    carousel_reset(g_c, 3, kInterval, near_wrap);

    // Unsigned arithmetic: near_wrap + kInterval wraps to a small number, 2 s after the wrap.
    TEST_ASSERT_FALSE(carousel_update(g_c, near_wrap + kInterval - 1));
    TEST_ASSERT_TRUE(carousel_update(g_c, near_wrap + kInterval));
    TEST_ASSERT_EQUAL_size_t(1, g_c.index);
}

/**
 * @brief Replacing the list keeps the timer: the current card's remaining time carries over.
 */
void test_replace_keeps_timer() {
    carousel_update(g_c, kStart + kInterval);  // -> card 1, timer restarts at kStart + kInterval
    carousel_replace(g_c, 5, 2);

    TEST_ASSERT_EQUAL_size_t(5, g_c.count);
    TEST_ASSERT_EQUAL_size_t(2, g_c.index);
    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + 2 * kInterval - 1));  // old deadline still applies
    TEST_ASSERT_TRUE(carousel_update(g_c, kStart + 2 * kInterval));
    TEST_ASSERT_EQUAL_size_t(3, g_c.index);
}

/**
 * @brief An index past the end of the new list is clamped to the last card.
 */
void test_replace_clamps_index() {
    carousel_replace(g_c, 2, 7);

    TEST_ASSERT_EQUAL_size_t(1, g_c.index);
}

/**
 * @brief An empty new list leaves index 0 and nothing to rotate to.
 */
void test_replace_with_empty_list() {
    carousel_replace(g_c, 0, 3);

    TEST_ASSERT_EQUAL_size_t(0, g_c.count);
    TEST_ASSERT_EQUAL_size_t(0, g_c.index);
    TEST_ASSERT_FALSE(carousel_update(g_c, kStart + 10 * kInterval));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_starts_at_first_card);
    RUN_TEST(test_holds_until_interval);
    RUN_TEST(test_advances_at_interval);
    RUN_TEST(test_interval_restarts_per_card);
    RUN_TEST(test_wraps_to_first);
    RUN_TEST(test_tap_advances_immediately);
    RUN_TEST(test_tap_restarts_timer);
    RUN_TEST(test_single_or_empty_never_advances);
    RUN_TEST(test_survives_clock_wrap);
    RUN_TEST(test_replace_keeps_timer);
    RUN_TEST(test_replace_clamps_index);
    RUN_TEST(test_replace_with_empty_list);
    return UNITY_END();
}
