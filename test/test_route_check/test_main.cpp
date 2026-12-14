// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for route_fits(): which routes are believable from a given position.
 *
 * Aircraft positions are at Atlanta airport unless a test says otherwise.
 */
#include <unity.h>

#include <cmath>  // NAN

#include "app/flight.h"
#include "app/geo.h"
#include "app/route_check.h"

constexpr GeoPoint kAtl{33.6367, -84.4281};
constexpr GeoPoint kOrd{41.9786, -87.9048};
constexpr GeoPoint kBos{42.3643, -71.0052};
constexpr GeoPoint kDtw{42.2124, -83.3534};
constexpr GeoPoint kLas{36.0801, -115.152};
constexpr GeoPoint kBur{34.1977, -118.3564};
constexpr GeoPoint kHnd{35.5523, 139.78};
constexpr GeoPoint kAdw{38.8108, -76.867};

/**
 * @brief Builds a route between two airports.
 *
 * @param from  Departure airport position.
 * @param to    Arrival airport position.
 * @return The route.
 */
static FlightRoute route(GeoPoint from, GeoPoint to) {
    FlightRoute r{};
    r.known = true;
    r.has_airports = true;
    r.origin_lat_deg = static_cast<float>(from.lat_deg);
    r.origin_lon_deg = static_cast<float>(from.lon_deg);
    r.destination_lat_deg = static_cast<float>(to.lat_deg);
    r.destination_lon_deg = static_cast<float>(to.lon_deg);
    return r;
}

void setUp() {}

void tearDown() {}

/** @brief A route that starts where the aircraft is fits, in either direction. */
void test_route_through_the_position_fits() {
    TEST_ASSERT_TRUE(route_fits(route(kAtl, kOrd), kAtl));
    TEST_ASSERT_TRUE(route_fits(route(kOrd, kAtl), kAtl));
}

/** @brief Real wrong answers: Detroit-Boston and Las Vegas-Burbank seen over Atlanta. */
void test_routes_far_from_the_position_do_not_fit() {
    TEST_ASSERT_FALSE(route_fits(route(kDtw, kBos), kAtl));
    TEST_ASSERT_FALSE(route_fits(route(kLas, kBur), kAtl));
}

/** @brief A short flight may stray by the minimum allowance even though 15% of it is less. */
void test_short_flight_gets_the_minimum_allowance() {
    const FlightRoute r = route({33.0, -84.0}, {34.0, -84.0});  // about 111 km

    TEST_ASSERT_TRUE(route_fits(r, {33.5, -84.8}));   // about 94 km of detour
    TEST_ASSERT_FALSE(route_fits(r, {33.5, -86.0}));  // about 270 km of detour
}

/** @brief On a very long flight the allowance stops growing at the maximum. */
void test_long_flight_allowance_is_capped() {
    // Tokyo to near Washington, seen over Atlanta: about 900 km of detour, under 15% of 10900 km.
    TEST_ASSERT_FALSE(route_fits(route(kHnd, kAdw), kAtl));
    TEST_ASSERT_TRUE(route_fits(route(kHnd, kAdw), {39.5, -78.0}));  // arriving from the west
}

/** @brief The same airport at both ends is not a believable route. */
void test_same_airport_both_ends_does_not_fit() {
    TEST_ASSERT_FALSE(route_fits(route(kAtl, kAtl), kAtl));
}

/** @brief Without airport positions or an aircraft position there is nothing to judge. */
void test_unverifiable_routes_are_allowed() {
    FlightRoute no_airports = route(kLas, kBur);
    no_airports.has_airports = false;

    TEST_ASSERT_TRUE(route_fits(no_airports, kAtl));
    TEST_ASSERT_TRUE(route_fits(route(kLas, kBur), {NAN, NAN}));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_route_through_the_position_fits);
    RUN_TEST(test_routes_far_from_the_position_do_not_fit);
    RUN_TEST(test_short_flight_gets_the_minimum_allowance);
    RUN_TEST(test_long_flight_allowance_is_capped);
    RUN_TEST(test_same_airport_both_ends_does_not_fit);
    RUN_TEST(test_unverifiable_routes_are_allowed);
    return UNITY_END();
}
