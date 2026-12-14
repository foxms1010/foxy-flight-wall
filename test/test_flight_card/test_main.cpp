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
 * @brief A flight with every line filled, using long but realistic values.
 *
 * @return The flight.
 */
static Flight crowded_flight() {
    Flight f = sample_flight();
    f.route.known = true;
    strncpy(f.route.airline, "China Southern Airlines Cargo", sizeof(f.route.airline) - 1);
    strncpy(f.route.origin_iata, "MMM", sizeof(f.route.origin_iata) - 1);
    strncpy(f.route.destination_iata, "WWW", sizeof(f.route.destination_iata) - 1);
    strncpy(f.aircraft.type, "Bombardier Global 7500", sizeof(f.aircraft.type) - 1);
    f.baro_altitude_m = 13700.0f;  // about 45000 ft
    f.velocity_mps = 320.0f;       // about 620 kt
    f.heading_deg = 359.0f;
    return f;
}

/**
 * @brief The important lines use the larger fonts.
 */
void test_important_lines_are_large() {
    lv_obj_t* large[] = {g_card.callsign, g_card.route};
    for (lv_obj_t* label : large) {
        TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_28, lv_obj_get_style_text_font(label, LV_PART_MAIN));
    }
    lv_obj_t* medium[] = {g_card.airline, g_card.altitude, g_card.speed, g_card.heading, g_card.distance};
    for (lv_obj_t* label : medium) {
        TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_20, lv_obj_get_style_text_font(label, LV_PART_MAIN));
    }
}

/**
 * @brief Altitude, speed and heading sit side by side, left to right.
 */
void test_numbers_share_a_row() {
    flight_card_show(g_card, crowded_flight(), 29.9, 63, 64);
    lv_obj_update_layout(g_card.root);
    lv_area_t altitude, speed, heading;
    lv_obj_get_coords(g_card.altitude, &altitude);
    lv_obj_get_coords(g_card.speed, &speed);
    lv_obj_get_coords(g_card.heading, &heading);

    TEST_ASSERT_EQUAL_INT32(altitude.y1, speed.y1);
    TEST_ASSERT_EQUAL_INT32(altitude.y1, heading.y1);
    TEST_ASSERT_TRUE(altitude.x2 < speed.x1);
    TEST_ASSERT_TRUE(speed.x2 < heading.x1);
}

/**
 * @brief With long values, every label is fully on screen and no two overlap.
 */
void test_crowded_card_fits_the_screen() {
    flight_card_show(g_card, crowded_flight(), 29.9, 63, 64);
    lv_obj_update_layout(g_card.root);
    lv_obj_t* labels[] = {g_card.callsign, g_card.airline, g_card.route,    g_card.aircraft,  g_card.altitude,
                          g_card.speed,    g_card.heading, g_card.distance, g_card.position, g_card.hint};
    constexpr size_t kCount = sizeof(labels) / sizeof(labels[0]);
    lv_area_t areas[kCount];
    for (size_t i = 0; i < kCount; ++i) {
        lv_obj_get_coords(labels[i], &areas[i]);
        TEST_ASSERT_TRUE(areas[i].x1 >= 0 && areas[i].y1 >= 0);
        TEST_ASSERT_TRUE(areas[i].x2 < platform_cfg::kDisplayWidth);
        TEST_ASSERT_TRUE(areas[i].y2 < platform_cfg::kDisplayHeight);
        for (size_t j = 0; j < i; ++j) {
            const bool apart = areas[i].x2 < areas[j].x1 || areas[j].x2 < areas[i].x1 ||
                               areas[i].y2 < areas[j].y1 || areas[j].y2 < areas[i].y1;
            TEST_ASSERT_TRUE(apart);
        }
    }
}

/**
 * @brief Recursively asserts that no descendant of @p obj takes taps away from the card.
 *
 * @param obj  Object whose children are checked.
 */
static void assert_children_not_clickable(lv_obj_t* obj) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* child = lv_obj_get_child(obj, i);
        TEST_ASSERT_FALSE(lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE));
        assert_children_not_clickable(child);
    }
}

/**
 * @brief A tap anywhere must reach the root, so nothing inside it may be clickable.
 */
void test_taps_reach_the_card() {
    assert_children_not_clickable(g_card.root);
}

/**
 * @brief The empty state hides the number captions, and the next flight brings them back.
 */
void test_numbers_hidden_when_empty() {
    flight_card_show_empty(g_card);
    TEST_ASSERT_TRUE(lv_obj_has_flag(g_card.stats, LV_OBJ_FLAG_HIDDEN));

    // The message is in the large title font; it must still fit on one line.
    lv_obj_update_layout(g_card.root);
    lv_area_t title;
    lv_obj_get_coords(g_card.callsign, &title);
    TEST_ASSERT_TRUE(title.x2 < platform_cfg::kDisplayWidth);

    flight_card_show(g_card, sample_flight(), 12.3, 0, 1);
    TEST_ASSERT_FALSE(lv_obj_has_flag(g_card.stats, LV_OBJ_FLAG_HIDDEN));
}

/**
 * @brief Every widget exists, and every label sits somewhere inside the card's root.
 */
void test_create_builds_all_widgets() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    lv_obj_t* labels[] = {g_card.callsign, g_card.airline, g_card.route, g_card.aircraft, g_card.altitude, g_card.speed,
                          g_card.heading, g_card.distance, g_card.position, g_card.hint};
    for (lv_obj_t* label : labels) {
        TEST_ASSERT_NOT_NULL(label);
        lv_obj_t* ancestor = lv_obj_get_parent(label);
        while (ancestor != nullptr && ancestor != g_card.root) {
            ancestor = lv_obj_get_parent(ancestor);
        }
        TEST_ASSERT_EQUAL_PTR(g_card.root, ancestor);
    }
}

/**
 * @brief The callsign is shown as given.
 */
void test_show_identity() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    flight_card_show(g_card, sample_flight(), 12.3, 0, 23);

    assert_label(g_card.callsign, "DAL1132");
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
 * @brief Without a route, the airline line is blank and the route line says it is unknown.
 */
void test_missing_route_says_unknown() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();  // route.known is false

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "");
    assert_label(g_card.route, strings::kRouteUnknown);
}

/**
 * @brief A route with only one airport known is reported as unknown rather than shown by half.
 */
void test_half_a_route_says_unknown() {
    TEST_ASSERT_NOT_NULL(g_card.root);
    Flight f = sample_flight();
    f.route.known = true;
    strncpy(f.route.origin_iata, "BOS", sizeof(f.route.origin_iata) - 1);  // no destination

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.route, strings::kRouteUnknown);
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
 * @brief A flight with no airline, whose route lookup has been answered.
 *
 * @return The flight, with an owner and type from the aircraft register.
 */
static Flight private_flight() {
    Flight f = sample_flight();
    f.route.checked = true;
    f.aircraft.known = true;
    strncpy(f.aircraft.type, "Cirrus SR22T", sizeof(f.aircraft.type) - 1);
    strncpy(f.aircraft.owner, "Example Aviation LLC", sizeof(f.aircraft.owner) - 1);
    return f;
}

/**
 * @brief With no airline, the airline line shows who the aircraft is registered to.
 */
void test_private_owner_replaces_missing_airline() {
    flight_card_show(g_card, private_flight(), 12.3, 0, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kPrivateOwnerFmt, "Example Aviation LLC");
    assert_label(g_card.airline, expected);
}

/**
 * @brief An airline name wins over the registered owner.
 */
void test_airline_wins_over_owner() {
    Flight f = private_flight();
    strncpy(f.route.airline, "Delta Air Lines", sizeof(f.route.airline) - 1);

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "Delta Air Lines");
}

/**
 * @brief Until the route lookup is answered, an airline flight must not be called private.
 */
void test_not_private_before_route_is_checked() {
    Flight f = private_flight();
    f.route.checked = false;

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "");
}

/**
 * @brief With no callsign there is nothing to check, so the owner is shown straight away.
 */
void test_no_callsign_shows_owner() {
    Flight f = private_flight();
    f.route.checked = false;
    f.callsign[0] = '\0';

    flight_card_show(g_card, f, 12.3, 0, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kPrivateOwnerFmt, "Example Aviation LLC");
    assert_label(g_card.airline, expected);
}

/**
 * @brief No airline and no owner leaves the line blank, not "Private: ".
 */
void test_no_owner_leaves_line_blank() {
    Flight f = private_flight();
    f.aircraft.owner[0] = '\0';

    flight_card_show(g_card, f, 12.3, 0, 23);

    assert_label(g_card.airline, "");
}

/**
 * @brief The bottom line shows the aircraft type, blank when unknown.
 */
void test_shows_aircraft_type() {
    flight_card_show(g_card, private_flight(), 12.3, 0, 23);
    assert_label(g_card.aircraft, "Cirrus SR22T");

    flight_card_show(g_card, sample_flight(), 12.3, 1, 23);
    assert_label(g_card.aircraft, "");
}

/**
 * @brief The longest owner name wraps to a second line, in full, and the card still fits.
 */
void test_longest_owner_is_shown_in_full_and_fits() {
    Flight f = crowded_flight();
    f.route.airline[0] = '\0';
    f.route.checked = true;
    strncpy(f.aircraft.owner, "Wwwwww Example Aviation Group LL", sizeof(f.aircraft.owner) - 1);

    flight_card_show(g_card, f, 29.9, 63, 64);
    lv_obj_update_layout(g_card.root);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kPrivateOwnerFmt, f.aircraft.owner);
    assert_label(g_card.airline, expected);
    lv_area_t footer;
    lv_obj_get_coords(g_card.aircraft, &footer);
    TEST_ASSERT_TRUE(footer.y2 < platform_cfg::kDisplayHeight);
}

/**
 * @brief A short line after a long one goes back to a single line.
 */
void test_airline_line_shrinks_again() {
    Flight long_owner = private_flight();
    strncpy(long_owner.aircraft.owner, "Wwwwww Example Aviation Group LL", sizeof(long_owner.aircraft.owner) - 1);
    flight_card_show(g_card, long_owner, 12.3, 0, 23);

    flight_card_show(g_card, private_flight(), 12.3, 1, 23);
    strncpy(long_owner.route.airline, "Delta", sizeof(long_owner.route.airline) - 1);
    flight_card_show(g_card, long_owner, 12.3, 2, 23);
    lv_obj_update_layout(g_card.root);

    TEST_ASSERT_EQUAL_INT32(lv_font_get_line_height(&lv_font_montserrat_20), lv_obj_get_height(g_card.airline));
}

/**
 * @brief A flight over Atlanta with a route between two other places.
 *
 * @param destination_lon  Longitude of the arrival airport (the other three are Las Vegas and
 *                         Burbank), so a test can choose a believable or wrong route.
 * @return The flight.
 */
static Flight routed_flight(float origin_lat, float origin_lon, float destination_lat, float destination_lon) {
    Flight f = sample_flight();  // at 33.57, -84.62
    f.route.known = true;
    f.route.has_airports = true;
    strncpy(f.route.origin_iata, "AAA", sizeof(f.route.origin_iata) - 1);
    strncpy(f.route.destination_iata, "BBB", sizeof(f.route.destination_iata) - 1);
    f.route.origin_lat_deg = origin_lat;
    f.route.origin_lon_deg = origin_lon;
    f.route.destination_lat_deg = destination_lat;
    f.route.destination_lon_deg = destination_lon;
    return f;
}

/**
 * @brief A route that doesn't fit the aircraft's position shows "Unknown route" instead.
 */
void test_wrong_route_shows_unknown() {
    flight_card_show(g_card, routed_flight(36.08f, -115.15f, 34.20f, -118.36f), 12.3, 0, 23);

    assert_label(g_card.route, strings::kRouteUnknown);
}

/**
 * @brief A route that does fit is shown as usual.
 */
void test_fitting_route_is_shown() {
    flight_card_show(g_card, routed_flight(33.64f, -84.43f, 41.98f, -87.90f), 12.3, 0, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kRouteFmt, "AAA", "BBB");
    assert_label(g_card.route, expected);
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_create_builds_all_widgets);
    RUN_TEST(test_important_lines_are_large);
    RUN_TEST(test_numbers_share_a_row);
    RUN_TEST(test_crowded_card_fits_the_screen);
    RUN_TEST(test_taps_reach_the_card);
    RUN_TEST(test_numbers_hidden_when_empty);
    RUN_TEST(test_show_identity);
    RUN_TEST(test_show_converted_numbers);
    RUN_TEST(test_show_distance_and_position);
    RUN_TEST(test_show_unknown_values);
    RUN_TEST(test_show_empty);
    RUN_TEST(test_show_airline_and_route);
    RUN_TEST(test_missing_route_says_unknown);
    RUN_TEST(test_half_a_route_says_unknown);
    RUN_TEST(test_route_does_not_linger_between_flights);
    RUN_TEST(test_private_owner_replaces_missing_airline);
    RUN_TEST(test_airline_wins_over_owner);
    RUN_TEST(test_not_private_before_route_is_checked);
    RUN_TEST(test_no_callsign_shows_owner);
    RUN_TEST(test_no_owner_leaves_line_blank);
    RUN_TEST(test_shows_aircraft_type);
    RUN_TEST(test_wrong_route_shows_unknown);
    RUN_TEST(test_fitting_route_is_shown);
    RUN_TEST(test_longest_owner_is_shown_in_full_and_fits);
    RUN_TEST(test_airline_line_shrinks_again);
    return UNITY_END();
}
