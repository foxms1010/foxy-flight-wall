// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for select_airborne_by_distance(): filtering and closest-first order.
 *
 * Builds small flight lists by hand around an observer at (0, 0), so the expected order is
 * obvious from the coordinates.
 */
#include <unity.h>

#include <cmath>    // NAN
#include <cstring>  // strncpy

#include "app/flight.h"
#include "app/flight_list.h"
#include "app/geo.h"

/** The viewer, where the equator meets the prime meridian. */
constexpr GeoPoint kObserver{0.0, 0.0};

/**
 * @brief Builds a flight with just the fields these tests care about.
 *
 * @param callsign   Name to identify it by in assertions.
 * @param lat        Latitude, degrees (NAN for unknown).
 * @param lon        Longitude, degrees (NAN for unknown).
 * @param on_ground  Whether it's on the ground.
 * @return The flight.
 */
static Flight make_flight(const char* callsign, double lat, double lon, bool on_ground) {
    Flight f{};  // zero every field first
    strncpy(f.callsign, callsign, sizeof(f.callsign) - 1);
    f.latitude_deg = lat;
    f.longitude_deg = lon;
    f.on_ground = on_ground;
    return f;
}

void setUp() {}
void tearDown() {}

/**
 * @brief Airborne flights come back nearest first, whatever order they arrived in.
 */
void test_sorts_closest_first() {
    Flight flights[] = {
        make_flight("FAR", 3.0, 0.0, false),
        make_flight("NEAR", 1.0, 0.0, false),
        make_flight("MID", 0.0, 2.0, false),
    };

    TEST_ASSERT_EQUAL_size_t(3, select_airborne_by_distance(flights, 3, kObserver));

    TEST_ASSERT_EQUAL_STRING("NEAR", flights[0].callsign);
    TEST_ASSERT_EQUAL_STRING("MID", flights[1].callsign);
    TEST_ASSERT_EQUAL_STRING("FAR", flights[2].callsign);
}

/**
 * @brief Aircraft on the ground are dropped, even when they're the closest.
 */
void test_drops_aircraft_on_ground() {
    Flight flights[] = {
        make_flight("GROUND", 0.1, 0.0, true),
        make_flight("AIR", 2.0, 0.0, false),
    };

    TEST_ASSERT_EQUAL_size_t(1, select_airborne_by_distance(flights, 2, kObserver));
    TEST_ASSERT_EQUAL_STRING("AIR", flights[0].callsign);
}

/**
 * @brief Aircraft with an unknown latitude or longitude are dropped.
 */
void test_drops_unknown_positions() {
    Flight flights[] = {
        make_flight("NOLAT", NAN, 1.0, false),
        make_flight("OK", 1.0, 1.0, false),
        make_flight("NOLON", 1.0, NAN, false),
    };

    TEST_ASSERT_EQUAL_size_t(1, select_airborne_by_distance(flights, 3, kObserver));
    TEST_ASSERT_EQUAL_STRING("OK", flights[0].callsign);
}

/**
 * @brief An empty list stays empty.
 */
void test_empty_list() {
    TEST_ASSERT_EQUAL_size_t(0, select_airborne_by_distance(nullptr, 0, kObserver));
}

/**
 * @brief flight_position() reads latitude and longitude into a GeoPoint.
 */
void test_flight_position() {
    const Flight f = make_flight("X", 12.5, -45.25, false);
    const GeoPoint p = flight_position(f);

    TEST_ASSERT_EQUAL_FLOAT(12.5f, static_cast<float>(p.lat_deg));
    TEST_ASSERT_EQUAL_FLOAT(-45.25f, static_cast<float>(p.lon_deg));
}

/**
 * @brief is_shown() is true only for aircraft in the air with a known position.
 */
void test_is_shown() {
    TEST_ASSERT_TRUE(is_shown(make_flight("AIR", 1.0, 1.0, false)));
    TEST_ASSERT_FALSE(is_shown(make_flight("GROUND", 1.0, 1.0, true)));
    TEST_ASSERT_FALSE(is_shown(make_flight("NOLAT", NAN, 1.0, false)));
    TEST_ASSERT_FALSE(is_shown(make_flight("NOLON", 1.0, NAN, false)));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sorts_closest_first);
    RUN_TEST(test_drops_aircraft_on_ground);
    RUN_TEST(test_drops_unknown_positions);
    RUN_TEST(test_empty_list);
    RUN_TEST(test_flight_position);
    RUN_TEST(test_is_shown);
    return UNITY_END();
}
