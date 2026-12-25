// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file test_main.cpp @brief Tests for the upload page's code check. */
#include <unity.h>

#include "app/update_gate.h"

static UpdateGate g_gate;

void setUp() { g_gate = UpdateGate{}; }
void tearDown() {}

/** @brief Nothing is allowed before the Update screen opens, or after it closes. */
void test_closed_refuses() {
    TEST_ASSERT_FALSE(g_gate.allow("0000"));
    g_gate.open(42);
    g_gate.close();
    TEST_ASSERT_FALSE(g_gate.allow("0042"));
}

/** @brief The code is four digits, and only it is accepted. */
void test_only_the_code_is_accepted() {
    g_gate.open(20007);
    TEST_ASSERT_EQUAL_STRING("0007", g_gate.code());
    TEST_ASSERT_FALSE(g_gate.allow("7"));
    TEST_ASSERT_FALSE(g_gate.allow("00070"));
    TEST_ASSERT_FALSE(g_gate.allow(""));
    TEST_ASSERT_TRUE(g_gate.allow("0007"));
}

/** @brief Guessing is stopped after a few wrong codes, until the screen is opened again. */
void test_locks_after_wrong_codes() {
    g_gate.open(1234);
    for (int i = 0; i < update_cfg::kMaxWrongCodes; ++i) {
        TEST_ASSERT_FALSE(g_gate.locked());
        TEST_ASSERT_FALSE(g_gate.allow("9999"));
    }
    TEST_ASSERT_TRUE(g_gate.locked());
    TEST_ASSERT_FALSE(g_gate.allow("1234"));
    g_gate.open(1234);
    TEST_ASSERT_TRUE(g_gate.allow("1234"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_closed_refuses);
    RUN_TEST(test_only_the_code_is_accepted);
    RUN_TEST(test_locks_after_wrong_codes);
    return UNITY_END();
}
