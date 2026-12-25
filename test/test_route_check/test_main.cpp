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
#include "app/route_record.h"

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

/**
 * @brief Builds a remembered route through the given airports, coded "A0", "A1", ...
 *
 * @param stops  Airport positions in order.
 * @param count  Number of stops.
 * @return The record.
 */
static RouteRecord record(const GeoPoint* stops, size_t count) {
    RouteRecord r{};
    r.stop_count = static_cast<uint8_t>(count);
    for (size_t i = 0; i < count; ++i) {
        r.stops[i].iata[0] = 'A';
        r.stops[i].iata[1] = static_cast<char>('0' + i);
        r.stops[i].lat_deg = static_cast<float>(stops[i].lat_deg);
        r.stops[i].lon_deg = static_cast<float>(stops[i].lon_deg);
    }
    return r;
}

/**
 * @brief A two-stop record fills the route's ends and leaves the airline alone.
 */
void test_apply_route_fills_the_only_leg() {
    const GeoPoint stops[] = {kAtl, kOrd};
    FlightRoute out{};
    out.airline[0] = 'X';

    apply_route(record(stops, 2), kAtl, NAN, &out);

    TEST_ASSERT_TRUE(out.known);
    TEST_ASSERT_TRUE(out.has_airports);
    TEST_ASSERT_EQUAL_STRING("A0", out.origin_iata);
    TEST_ASSERT_EQUAL_STRING("A1", out.destination_iata);
    TEST_ASSERT_EQUAL_STRING("X", out.airline);
}

/**
 * @brief On a multi-stop route the leg the aircraft is on is chosen.
 */
void test_apply_route_picks_the_leg_that_fits() {
    const GeoPoint stops[] = {kLas, kAtl, kBos};
    FlightRoute out{};

    apply_route(record(stops, 3), {37.5, -77.4}, NAN, &out);  // Virginia: between Atlanta and Boston

    TEST_ASSERT_EQUAL_STRING("A1", out.origin_iata);
    TEST_ASSERT_EQUAL_STRING("A2", out.destination_iata);
}

/**
 * @brief Out and back, both legs fit: the heading says which way the aircraft is going.
 */
void test_apply_route_uses_heading_for_out_and_back() {
    const GeoPoint stops[] = {kAtl, kOrd, kAtl};
    const GeoPoint halfway{37.8, -86.2};
    FlightRoute north{};
    FlightRoute south{};

    apply_route(record(stops, 3), halfway, 340.0f, &north);
    apply_route(record(stops, 3), halfway, 160.0f, &south);

    TEST_ASSERT_EQUAL_STRING("A1", north.destination_iata);
    TEST_ASSERT_EQUAL_STRING("A2", south.destination_iata);
}

/**
 * @brief Out and back with no heading: it could be either, so neither is claimed.
 */
void test_apply_route_without_heading_stays_empty_when_ambiguous() {
    const GeoPoint stops[] = {kAtl, kOrd, kAtl};
    FlightRoute out{};

    apply_route(record(stops, 3), {37.8, -86.2}, NAN, &out);

    TEST_ASSERT_FALSE(out.known);
    TEST_ASSERT_EQUAL_STRING("", out.destination_iata);
}

/**
 * @brief When no leg fits, the first is filled in and route_fits() rejects it for the card.
 */
void test_apply_route_keeps_a_route_that_does_not_fit() {
    const GeoPoint stops[] = {kLas, kBur};
    FlightRoute out{};

    apply_route(record(stops, 2), kAtl, 90.0f, &out);

    TEST_ASSERT_TRUE(out.known);
    TEST_ASSERT_FALSE(route_fits(out, kAtl));
}

/**
 * @brief A record with no usable stops changes nothing.
 */
void test_apply_route_ignores_an_empty_record() {
    FlightRoute out{};

    apply_route(RouteRecord{}, kAtl, 90.0f, &out);

    TEST_ASSERT_FALSE(out.known);
}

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

/** Roughly halfway between Atlanta and Chicago, far from both. */
constexpr GeoPoint kEnRoute{37.8, -86.2};

/** @brief Flying roughly toward the destination passes. */
void test_heading_toward_destination_fits() {
    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), kEnRoute, 340.0f));
    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), kEnRoute, 60.0f));  // about 80 degrees off
}

/** @brief Flying away from the destination, far from both airports, fails. */
void test_heading_away_from_destination_does_not_fit() {
    TEST_ASSERT_FALSE(heading_fits(route(kAtl, kOrd), kEnRoute, 160.0f));
    TEST_ASSERT_FALSE(heading_fits(route(kAtl, kOrd), kEnRoute, 90.0f));  // over 90 degrees off
}

/** @brief Departures and arrivals turn every way, so nothing is judged near either airport. */
void test_heading_is_ignored_near_an_airport() {
    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), {34.3, -84.6}, 180.0f));  // just out of Atlanta
    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), {41.3, -87.7}, 180.0f));  // nearly at Chicago
}

/** @brief A plane cruising past an airport isn't turning for a runway, so it is still judged. */
void test_heading_is_judged_near_an_airport_when_high() {
    const GeoPoint near_atlanta{34.3, -84.6};
    TEST_ASSERT_FALSE(heading_fits(route(kOrd, kAtl), near_atlanta, 0.0f, 10360.0f));  // 34,000 ft
    TEST_ASSERT_TRUE(heading_fits(route(kOrd, kAtl), near_atlanta, 0.0f, 3000.0f));
}

/** @brief Without a heading, a position or airport positions there is nothing to judge. */
void test_unverifiable_headings_are_allowed() {
    FlightRoute no_airports = route(kAtl, kOrd);
    no_airports.has_airports = false;

    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), kEnRoute, NAN));
    TEST_ASSERT_TRUE(heading_fits(route(kAtl, kOrd), {NAN, NAN}, 160.0f));
    TEST_ASSERT_TRUE(heading_fits(no_airports, kEnRoute, 160.0f));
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
    RUN_TEST(test_apply_route_fills_the_only_leg);
    RUN_TEST(test_apply_route_picks_the_leg_that_fits);
    RUN_TEST(test_apply_route_uses_heading_for_out_and_back);
    RUN_TEST(test_apply_route_without_heading_stays_empty_when_ambiguous);
    RUN_TEST(test_apply_route_keeps_a_route_that_does_not_fit);
    RUN_TEST(test_apply_route_ignores_an_empty_record);
    RUN_TEST(test_heading_toward_destination_fits);
    RUN_TEST(test_heading_away_from_destination_does_not_fit);
    RUN_TEST(test_heading_is_ignored_near_an_airport);
    RUN_TEST(test_heading_is_judged_near_an_airport_when_high);
    RUN_TEST(test_unverifiable_headings_are_allowed);
    return UNITY_END();
}
