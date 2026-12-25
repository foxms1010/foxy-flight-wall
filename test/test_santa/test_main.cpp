// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file test_main.cpp @brief Tests for Eastern time, the sleigh's flight and quiet hours. */
#include <unity.h>

#include "app/local_time.h"
#include "app/quiet_hours.h"
#include "app/santa.h"

constexpr GeoPoint kHome{33.64, -84.43};

void setUp() {}
void tearDown() {}

/** @brief Winter is UTC-5 and summer UTC-4; late evening is still the same local day. */
void test_eastern_time() {
    const LocalTime winter = eastern_time(1798131600u);  // 2026-12-24 17:00 UTC
    TEST_ASSERT_EQUAL_INT(12, winter.month);
    TEST_ASSERT_EQUAL_INT(24, winter.day);
    TEST_ASSERT_EQUAL_INT(12, winter.hour);
    TEST_ASSERT_EQUAL_INT(0, winter.minute);
    TEST_ASSERT_EQUAL_INT(7, eastern_time(1798131600u + 7 * 60).minute);
    const LocalTime summer = eastern_time(1783180800u);  // 2026-07-04 16:00 UTC
    TEST_ASSERT_EQUAL_INT(7, summer.month);
    TEST_ASSERT_EQUAL_INT(12, summer.hour);
    TEST_ASSERT_EQUAL_INT(24, eastern_time(1798131600u + 11 * 3600).day);  // 04:00 UTC on the 25th
}

/** @brief In on the 24th, out on the 25th, nothing otherwise. */
void test_legs() {
    TEST_ASSERT_TRUE(santa_leg(eastern_time(1798131600u)) == SantaLeg::kInbound);
    TEST_ASSERT_TRUE(santa_leg(eastern_time(1798218000u)) == SantaLeg::kOutbound);
    TEST_ASSERT_TRUE(santa_leg(eastern_time(1798304400u)) == SantaLeg::kNone);
}

/** @brief The distance left falls through the day, and presents are all gone going back. */
void test_status() {
    const SantaStatus noon = santa_status(eastern_time(1798131600u), kHome);
    const SantaStatus evening = santa_status(eastern_time(1798131600u + 6 * 3600), kHome);
    TEST_ASSERT_TRUE(evening.remaining_km < noon.remaining_km);
    TEST_ASSERT_TRUE(noon.remaining_km > 2000.0 && noon.remaining_km < 4000.0);  // half of ~6,260 km
    TEST_ASSERT_TRUE(noon.presents > 0 && evening.presents < noon.presents);
    TEST_ASSERT_EQUAL_INT(0, santa_status(eastern_time(1798218000u), kHome).presents);
}

/** @brief Quiet hours run over midnight. */
void test_quiet_hours() {
    TEST_ASSERT_FALSE(quiet::contains(quiet::kNever, 420, 180));
    TEST_ASSERT_TRUE(quiet::contains(1350, 390, 1350));  // 10:30 pm to 6:30 am
    TEST_ASSERT_FALSE(quiet::contains(1350, 390, 1349));
    TEST_ASSERT_TRUE(quiet::contains(1350, 390, 389));
    TEST_ASSERT_FALSE(quiet::contains(1350, 390, 390));
    TEST_ASSERT_TRUE(quiet::contains(61, 63, 62));       // within one night
    TEST_ASSERT_FALSE(quiet::contains(61, 63, 63));
    TEST_ASSERT_FALSE(quiet::contains(360, 360, 360));   // the same time is never off
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_eastern_time);
    RUN_TEST(test_legs);
    RUN_TEST(test_status);
    RUN_TEST(test_quiet_hours);
    return UNITY_END();
}
