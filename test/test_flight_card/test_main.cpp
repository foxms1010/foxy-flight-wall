// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the flight card: what each label shows for a given aircraft.
 *
 * Runs headless, like test_ui. Expected text is built from the same strings.h formats and
 * unit constants the card uses, so rewording a label doesn't break these tests.
 */
#include <lvgl.h>
#include <unity.h>

#include <cmath>    // NAN, lround
#include <cstdio>   // snprintf
#include <cstring>  // strncpy

#include "app/flight.h"
#include "app/flight_card.h"
#include "app/strings.h"
#include "platform/fake/platform_config.h"

/** Big enough for any line on the card. */
constexpr size_t kTextSize = 48;

static FlightCardHandles g_card;  ///< Card under test, built by setUp().

/**
 * @brief A realistic airborne flight: the fixture's DAL1132 over Atlanta.
 *
 * @return The flight.
 */
static Flight sample_flight() {
    Flight f{};
    strncpy(f.icao24, "adecb6", sizeof(f.icao24) - 1);
    strncpy(f.callsign, "DAL1132", sizeof(f.callsign) - 1);
    strncpy(f.origin_country, "United States", sizeof(f.origin_country) - 1);
    f.latitude_deg = 33.5715;
    f.longitude_deg = -84.6158;
    f.baro_altitude_m = 3672.84f;
    f.velocity_mps = 213.27f;
    f.heading_deg = 43.24f;
    f.on_ground = false;
    return f;
}

/**
 * @brief Asserts that a label exists and shows exactly @p expected.
 *
 * @param label     Label to check.
 * @param expected  Text it should show.
 */
static void assert_label(lv_obj_t* label, const char* expected) {
    TEST_ASSERT_NOT_NULL(label);
    TEST_ASSERT_EQUAL_STRING(expected, lv_label_get_text(label));
}

/**
 * @brief Runs before every test: starts LVGL with a headless display and builds a card.
 */
void setUp() {
    lv_init();
    lv_display_create(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
    g_card = flight_card_create(lv_screen_active());
}

/**
 * @brief Runs after every test: shuts LVGL down, freeing the card.
 */
void tearDown() {
    lv_deinit();
    g_card = FlightCardHandles{};
}

/**
 * @brief Every widget exists, and every label sits inside the card's root.
 */
void test_create_builds_all_widgets() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    lv_obj_t* labels[] = {g_card.callsign, g_card.airline, g_card.route, g_card.country, g_card.altitude, g_card.speed,
                          g_card.heading, g_card.distance, g_card.position, g_card.hint};
    for (lv_obj_t* label : labels) {
        TEST_ASSERT_NOT_NULL(label);
        TEST_ASSERT_EQUAL_PTR(g_card.root, lv_obj_get_parent(label));
    }
}

/**
 * @brief Callsign and country are shown as given.
 */
void test_show_identity() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    flight_card_show(g_card, sample_flight(), 12.3, 0, 23);

    assert_label(g_card.callsign, "DAL1132");
    assert_label(g_card.country, "United States");
}

/**
 * @brief Altitude, speed and heading are converted to aviation units and rounded.
 */
void test_show_converted_numbers() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    const Flight f = sample_flight();
    flight_card_show(g_card, f, 12.3, 0, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kAltitudeFmt, lround(f.baro_altitude_m * units::kFeetPerMetre));
    assert_label(g_card.altitude, expected);  // 3672.84 m is about 12050 ft

    snprintf(expected, sizeof(expected), strings::kSpeedFmt, lround(f.velocity_mps * units::kKnotsPerMps));
    assert_label(g_card.speed, expected);  // 213.27 m/s is about 415 kt

    snprintf(expected, sizeof(expected), strings::kHeadingFmt, lround(f.heading_deg));
    assert_label(g_card.heading, expected);
}

/**
 * @brief Distance to one decimal, and a 1-based "n / total" counter.
 */
void test_show_distance_and_position() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    flight_card_show(g_card, sample_flight(), 12.345, 1, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kDistanceFmt, 12.345);
    assert_label(g_card.distance, expected);

    snprintf(expected, sizeof(expected), strings::kCardPositionFmt, 2u, 23u);  // index 1 is card 2
    assert_label(g_card.position, expected);
}

/**
 * @brief Values the aircraft didn't report show as "--" instead of a number.
 */
void test_show_unknown_values() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();
    f.callsign[0] = '\0';
    f.baro_altitude_m = NAN;
    f.velocity_mps = NAN;
    f.heading_deg = NAN;
    flight_card_show(g_card, f, NAN, 0, 1);

    assert_label(g_card.callsign, strings::kNoCallsign);
    assert_label(g_card.altitude, strings::kAltitudeUnknown);
    assert_label(g_card.speed, strings::kSpeedUnknown);
    assert_label(g_card.heading, strings::kHeadingUnknown);
    assert_label(g_card.distance, strings::kDistanceUnknown);
}

/**
 * @brief The empty state shows the "no flights" message and blanks the other lines.
 */
void test_show_empty() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    flight_card_show(g_card, sample_flight(), 12.3, 0, 23);  // fill it first, so blanking is visible
    flight_card_show_empty(g_card);

    assert_label(g_card.callsign, strings::kNoFlights);
    assert_label(g_card.altitude, "");
    assert_label(g_card.position, "");
    assert_label(g_card.hint, "");
    assert_label(g_card.airline, "");
    assert_label(g_card.route, "");
}

/**
 * @brief A known route shows the airline name and "origin > destination" airport codes.
 */
void test_show_airline_and_route() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();
    f.route.known = true;
    strncpy(f.route.airline, "Delta Air Lines", sizeof(f.route.airline) - 1);
    strncpy(f.route.origin_iata, "BOS", sizeof(f.route.origin_iata) - 1);
    strncpy(f.route.destination_iata, "ATL", sizeof(f.route.destination_iata) - 1);

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "Delta Air Lines");
    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kRouteFmt, "BOS", "ATL");
    assert_label(g_card.route, expected);
}

/**
 * @brief Without a route, the airline and route lines are blank (not "unknown" placeholders).
 */
void test_unknown_route_is_blank() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();  // route.known is false

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "");
    assert_label(g_card.route, "");
}

/**
 * @brief A route with only one airport known shows no route line rather than half of one.
 */
void test_half_a_route_is_blank() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();
    f.route.known = true;
    strncpy(f.route.origin_iata, "BOS", sizeof(f.route.origin_iata) - 1);  // no destination

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.route, "");
}

/**
 * @brief Showing a flight without a route after one with a route clears the old lines.
 */
void test_route_does_not_linger_between_flights() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight with_route = sample_flight();
    with_route.route.known = true;
    strncpy(with_route.route.airline, "Delta Air Lines", sizeof(with_route.route.airline) - 1);
    flight_card_show(g_card, with_route, 12.3, 0, 23);

    flight_card_show(g_card, sample_flight(), 12.3, 1, 23);

    assert_label(g_card.airline, "");
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_create_builds_all_widgets);
    RUN_TEST(test_show_identity);
    RUN_TEST(test_show_converted_numbers);
    RUN_TEST(test_show_distance_and_position);
    RUN_TEST(test_show_unknown_values);
    RUN_TEST(test_show_empty);
    RUN_TEST(test_show_airline_and_route);
    RUN_TEST(test_unknown_route_is_blank);
    RUN_TEST(test_half_a_route_is_blank);
    RUN_TEST(test_route_does_not_linger_between_flights);
    return UNITY_END();
}
