// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for AsyncRefresh: one refresh at a time, results reported exactly once,
 *        and a real second thread finishing a refresh.
 */
#include <unity.h>

#include <new>  // placement new
#include <thread>

#include "app/async_refresh.h"

static AsyncRefresh g_r;  ///< State machine under test, recreated by setUp().

/**
 * @brief Runs before every test: rebuilds g_r in place, back in its idle state.
 *
 * std::atomic can't be assigned, so `g_r = AsyncRefresh{}` doesn't compile; constructing a new
 * object on top of the old one (it has nothing to clean up) does the same job.
 */
void setUp() {
    new (&g_r) AsyncRefresh();
}

void tearDown() {}

/**
 * @brief From idle, a refresh can start.
 */
void test_idle_can_start() {
    TEST_ASSERT_TRUE(g_r.try_start());
}

/**
 * @brief While one refresh is running, another can't start.
 */
void test_cannot_start_while_busy() {
    g_r.try_start();

    TEST_ASSERT_FALSE(g_r.try_start());
}

/**
 * @brief Nothing to take while the refresh is still running, and taking doesn't disturb it.
 */
void test_take_while_busy_gives_nothing() {
    g_r.try_start();

    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_r.take());
    TEST_ASSERT_FALSE(g_r.try_start());  // still busy
}

/**
 * @brief A finished refresh is reported once, then the machine is free again.
 */
void test_updated_result_reported_once() {
    g_r.try_start();
    g_r.finish(FetchStatus::kUpdated);

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_r.take());
    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_r.take());
    TEST_ASSERT_TRUE(g_r.try_start());
}

/**
 * @brief A failure is reported too.
 */
void test_failed_result_reported() {
    g_r.try_start();
    g_r.finish(FetchStatus::kFailed);

    TEST_ASSERT_TRUE(FetchStatus::kFailed == g_r.take());
}

/**
 * @brief A new refresh can't start until the last result has been taken, so it can't be lost.
 */
void test_cannot_start_before_result_taken() {
    g_r.try_start();
    g_r.finish(FetchStatus::kUpdated);

    TEST_ASSERT_FALSE(g_r.try_start());
    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_r.take());  // the result survived the attempt
}

/**
 * @brief finish() without a started refresh is ignored.
 */
void test_finish_without_start_is_ignored() {
    g_r.finish(FetchStatus::kUpdated);

    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_r.take());
}

/**
 * @brief A real second thread finishes the refresh and the first thread sees it.
 */
void test_result_crosses_threads() {
    TEST_ASSERT_TRUE(g_r.try_start());

    std::thread worker([] { g_r.finish(FetchStatus::kUpdated); });
    worker.join();

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_r.take());
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_idle_can_start);
    RUN_TEST(test_cannot_start_while_busy);
    RUN_TEST(test_take_while_busy_gives_nothing);
    RUN_TEST(test_updated_result_reported_once);
    RUN_TEST(test_failed_result_reported);
    RUN_TEST(test_cannot_start_before_result_taken);
    RUN_TEST(test_finish_without_start_is_ignored);
    RUN_TEST(test_result_crosses_threads);
    return UNITY_END();
}
