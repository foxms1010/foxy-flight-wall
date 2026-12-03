// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for IntervalTimer: when it fires, how it restarts, and clock wrap-around.
 */
#include <unity.h>

#include <cstdint>  // uint32_t, UINT32_MAX

#include "app/interval_timer.h"

/** Interval used in these tests. */
constexpr uint32_t kInterval = 30000;

/** An arbitrary start time, so tests don't accidentally rely on starting at 0. */
constexpr uint32_t kStart = 5000;

static IntervalTimer g_t;  ///< Timer under test, reset by setUp().

void setUp() {
    interval_timer_reset(g_t, kInterval, kStart);
}

void tearDown() {}

/**
 * @brief Nothing fires before the interval is up: 1 ms early is still too early.
 */
void test_not_due_before_interval() {
    TEST_ASSERT_FALSE(interval_timer_due(g_t, kStart + kInterval - 1));
}

/**
 * @brief It fires at exactly the interval.
 */
void test_due_at_interval() {
    TEST_ASSERT_TRUE(interval_timer_due(g_t, kStart + kInterval));
}

/**
 * @brief After firing, it counts a full new interval from that moment.
 */
void test_restarts_after_firing() {
    interval_timer_due(g_t, kStart + kInterval);

    TEST_ASSERT_FALSE(interval_timer_due(g_t, kStart + kInterval + 1));
    TEST_ASSERT_FALSE(interval_timer_due(g_t, kStart + 2 * kInterval - 1));
    TEST_ASSERT_TRUE(interval_timer_due(g_t, kStart + 2 * kInterval));
}

/**
 * @brief A late check fires once, not once per missed interval.
 */
void test_late_check_fires_once() {
    const uint32_t very_late = kStart + 5 * kInterval + 123;

    TEST_ASSERT_TRUE(interval_timer_due(g_t, very_late));
    TEST_ASSERT_FALSE(interval_timer_due(g_t, very_late + 1));  // no burst of catch-up firings
}

/**
 * @brief reset() restarts the interval from the given time.
 */
void test_reset_restarts() {
    interval_timer_reset(g_t, kInterval, kStart + 1000);

    TEST_ASSERT_FALSE(interval_timer_due(g_t, kStart + kInterval));
    TEST_ASSERT_TRUE(interval_timer_due(g_t, kStart + 1000 + kInterval));
}

/**
 * @brief It still works when the 32-bit millisecond clock wraps around to 0.
 */
void test_survives_clock_wrap() {
    const uint32_t near_wrap = UINT32_MAX - 1000;
    interval_timer_reset(g_t, kInterval, near_wrap);

    TEST_ASSERT_FALSE(interval_timer_due(g_t, near_wrap + kInterval - 1));  // wraps past 0 in between
    TEST_ASSERT_TRUE(interval_timer_due(g_t, near_wrap + kInterval));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_not_due_before_interval);
    RUN_TEST(test_due_at_interval);
    RUN_TEST(test_restarts_after_firing);
    RUN_TEST(test_late_check_fires_once);
    RUN_TEST(test_reset_restarts);
    RUN_TEST(test_survives_clock_wrap);
    return UNITY_END();
}
