// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the flight card: what it shows for a given aircraft, and where.
 *
 * Runs headless. Expected text is built from the same strings.h formats and unit constants the
 * card uses, so rewording a label doesn't break these tests. Layout tests run at both screen
 * sizes the app targets (320x240 and 800x480).
 */
#include <lvgl.h>
#include <unity.h>

#include <cmath>    // NAN, lround
#include <cstdio>   // snprintf
#include <cstring>  // strncpy
#include <initializer_list>

#include "app/flight.h"
#include "app/flight_card.h"
#include "app/strings.h"
#include "app/theme.h"
#include "platform/fake/platform_config.h"

/** Big enough for any line on the card. */
constexpr size_t kTextSize = 48;

/** A compass bearing that reads as north-west. */
constexpr double kNorthWestDeg = 315.0;

static FlightCardHandles g_card;  ///< Card under test, built by setUp() or build_card().

/**
 * @brief Starts LVGL with a headless display of the given size and builds a card on it.
 *
 * @param width   Display width in pixels.
 * @param height  Display height in pixels.
 */
static void build_card(int32_t width, int32_t height) {
    lv_init();
    lv_display_create(width, height);
    g_card = flight_card_create(lv_screen_active());
}

/**
 * @brief Throws away the card from setUp() and builds one on the large screen instead.
 */
static void use_large_screen() {
    lv_deinit();
    build_card(platform_cfg::kLargeDisplayWidth, platform_cfg::kLargeDisplayHeight);
}

/** Runs before every test: a card on the small (CYD) screen. */
void setUp() {
    build_card(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
}

/** Runs after every test: shuts LVGL down, freeing the card. */
void tearDown() {
    lv_deinit();
    g_card = FlightCardHandles{};
}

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
    f.heading_deg = 315.0f;        // "NW", the widest compass point
    return f;
}

/**
 * @brief Shows a flight 12.3 km north-west of the viewer, as card 1 of 23.
 *
 * @param flight  Aircraft to show.
 */
static void show(const Flight& flight) {
    flight_card_show(g_card, flight, 12.3, kNorthWestDeg, 0, 23);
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

/** True if @p obj or anything it sits in is hidden. */
static bool is_hidden(lv_obj_t* obj) {
    for (; obj != nullptr; obj = lv_obj_get_parent(obj)) {
        if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Where an object is on screen, after layout.
 *
 * @param obj  Object to measure.
 * @return Its rectangle in screen pixels.
 */
static lv_area_t area_of(lv_obj_t* obj) {
    lv_obj_update_layout(g_card.root);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    return area;
}

/** The font a label draws with. */
static const lv_font_t* font_of(lv_obj_t* label) {
    return lv_obj_get_style_text_font(label, LV_PART_MAIN);
}

/**
 * @brief Every widget exists and sits somewhere inside the card's root.
 */
void test_create_builds_all_widgets() {
    lv_obj_t* widgets[] = {g_card.callsign,    g_card.airline,       g_card.badge,   g_card.distance,
                           g_card.distance_unit, g_card.route_tile,  g_card.origin,  g_card.plane,
                           g_card.destination, g_card.route_unknown, g_card.stats,   g_card.altitude,
                           g_card.speed,       g_card.heading_arrow, g_card.heading, g_card.details,
                           g_card.aircraft,    g_card.position,      g_card.gear,    g_card.pin,
                           g_card.location,    g_card.hint};
    TEST_ASSERT_NOT_NULL(g_card.root);
    for (lv_obj_t* widget : widgets) {
        TEST_ASSERT_NOT_NULL(widget);
        lv_obj_t* ancestor = lv_obj_get_parent(widget);
        while (ancestor != nullptr && ancestor != g_card.root) {
            ancestor = lv_obj_get_parent(ancestor);
        }
        TEST_ASSERT_EQUAL_PTR(g_card.root, ancestor);
    }
}

/**
 * @brief The night-sky colours: navy background, and an always-orange location.
 */
void test_night_sky_colors() {
    TEST_ASSERT_TRUE(lv_color_eq(lv_color_hex(theme::kBackground),
                                 lv_obj_get_style_bg_color(g_card.root, LV_PART_MAIN)));
    TEST_ASSERT_TRUE(lv_color_eq(lv_color_hex(theme::kTile),
                                 lv_obj_get_style_bg_color(g_card.route_tile, LV_PART_MAIN)));
    TEST_ASSERT_TRUE(lv_color_eq(lv_color_hex(theme::kLocation),
                                 lv_obj_get_style_text_color(g_card.location, LV_PART_MAIN)));
}

/**
 * @brief On the small screen: 28 for the title and route, 20 for the values.
 */
void test_small_screen_fonts() {
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_28, font_of(g_card.callsign));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_28, font_of(g_card.origin));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_20, font_of(g_card.altitude));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_20, font_of(g_card.distance));
}

/**
 * @brief The large screen uses larger fonts, chosen from the display size.
 */
void test_large_screen_fonts() {
    use_large_screen();

    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_48, font_of(g_card.callsign));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_48, font_of(g_card.origin));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_32, font_of(g_card.altitude));
    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_32, font_of(g_card.distance));
}

/**
 * @brief The callsign is shown as given, and a missing one says so.
 */
void test_show_callsign() {
    show(sample_flight());
    assert_label(g_card.callsign, "DAL1132");

    Flight nameless = sample_flight();
    nameless.callsign[0] = '\0';
    show(nameless);
    assert_label(g_card.callsign, strings::kNoCallsign);
}

/**
 * @brief The badge shows the distance to one decimal, and "km" with the direction to look.
 */
void test_badge_shows_distance_and_direction() {
    flight_card_show(g_card, sample_flight(), 12.345, kNorthWestDeg, 0, 23);

    assert_label(g_card.distance, "12.3");
    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kDistanceUnitFmt, strings::kCompassPoints[7]);  // NW
    assert_label(g_card.distance_unit, expected);
}

/**
 * @brief The badge is in the top right corner, beside the callsign.
 */
void test_badge_is_top_right() {
    show(sample_flight());

    const lv_area_t badge = area_of(g_card.badge);
    const lv_area_t callsign = area_of(g_card.callsign);
    TEST_ASSERT_TRUE(badge.x1 > platform_cfg::kDisplayWidth / 2);
    TEST_ASSERT_TRUE(badge.y1 < platform_cfg::kDisplayHeight / 4);
    TEST_ASSERT_TRUE(callsign.x2 < badge.x1);
}

/**
 * @brief Altitude and speed are converted to aviation units and rounded; heading is the
 *        compass point the aircraft is flying.
 */
void test_show_tile_values() {
    const Flight f = sample_flight();  // heading 43 degrees: north-east
    show(f);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kAltitudeFmt, lround(f.baro_altitude_m * units::kFeetPerMetre));
    assert_label(g_card.altitude, expected);
    snprintf(expected, sizeof(expected), strings::kSpeedFmt, lround(f.velocity_mps * units::kKnotsPerMps));
    assert_label(g_card.speed, expected);
    assert_label(g_card.heading, strings::kCompassPoints[1]);
    TEST_ASSERT_FALSE(is_hidden(g_card.heading_arrow));
}

/**
 * @brief The three tiles sit side by side, left to right.
 */
void test_tiles_share_a_row() {
    show(crowded_flight());

    const lv_area_t altitude = area_of(g_card.altitude);
    const lv_area_t speed = area_of(g_card.speed);
    const lv_area_t heading = area_of(g_card.heading);
    TEST_ASSERT_TRUE(altitude.x2 < speed.x1);
    TEST_ASSERT_TRUE(speed.x2 < heading.x1);
    TEST_ASSERT_EQUAL_INT32(altitude.y1, speed.y1);
}

/**
 * @brief Values the aircraft didn't report show as "--", with no arrow and no direction.
 */
void test_show_unknown_values() {
    Flight f = sample_flight();
    f.baro_altitude_m = NAN;
    f.velocity_mps = NAN;
    f.heading_deg = NAN;
    flight_card_show(g_card, f, NAN, NAN, 0, 1);

    assert_label(g_card.altitude, strings::kAltitudeUnknown);
    assert_label(g_card.speed, strings::kSpeedUnknown);
    assert_label(g_card.heading, strings::kHeadingUnknown);
    TEST_ASSERT_TRUE(is_hidden(g_card.heading_arrow));
    assert_label(g_card.distance, strings::kDistanceUnknown);
    assert_label(g_card.distance_unit, strings::kDistanceUnit);
}

/**
 * @brief The counter counts from 1.
 */
void test_show_position() {
    flight_card_show(g_card, sample_flight(), 12.3, kNorthWestDeg, 1, 23);

    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kCardPositionFmt, 2u, 23u);
    assert_label(g_card.position, expected);
}

/** Asserts that the route tile shows these two airport codes and the plane between them. */
static void assert_route(const char* origin, const char* destination) {
    TEST_ASSERT_FALSE(is_hidden(g_card.origin));
    TEST_ASSERT_FALSE(is_hidden(g_card.plane));
    TEST_ASSERT_FALSE(is_hidden(g_card.destination));
    TEST_ASSERT_TRUE(is_hidden(g_card.route_unknown));
    assert_label(g_card.origin, origin);
    assert_label(g_card.destination, destination);
}

/** Asserts that the route tile says the route is unknown, and nothing else. */
static void assert_route_unknown() {
    TEST_ASSERT_TRUE(is_hidden(g_card.origin));
    TEST_ASSERT_TRUE(is_hidden(g_card.plane));
    TEST_ASSERT_TRUE(is_hidden(g_card.destination));
    TEST_ASSERT_FALSE(is_hidden(g_card.route_unknown));
    assert_label(g_card.route_unknown, strings::kRouteUnknown);
}

/**
 * @brief A known route shows the airline name and both airport codes around a plane.
 */
void test_show_airline_and_route() {
    Flight f = sample_flight();
    f.route.known = true;
    strncpy(f.route.airline, "Delta Air Lines", sizeof(f.route.airline) - 1);
    strncpy(f.route.origin_iata, "BOS", sizeof(f.route.origin_iata) - 1);
    strncpy(f.route.destination_iata, "ATL", sizeof(f.route.destination_iata) - 1);

    show(f);

    assert_label(g_card.airline, "Delta Air Lines");
    assert_route("BOS", "ATL");
    const lv_area_t origin = area_of(g_card.origin);
    const lv_area_t plane = area_of(g_card.plane);
    const lv_area_t destination = area_of(g_card.destination);
    TEST_ASSERT_TRUE(origin.x2 < plane.x1);
    TEST_ASSERT_TRUE(plane.x2 < destination.x1);
}

/**
 * @brief Without a route, or with only one end of it, the route is unknown.
 */
void test_missing_or_half_route_says_unknown() {
    show(sample_flight());
    assert_label(g_card.airline, "");
    assert_route_unknown();

    Flight half = sample_flight();
    half.route.known = true;
    strncpy(half.route.origin_iata, "BOS", sizeof(half.route.origin_iata) - 1);
    show(half);
    assert_route_unknown();
}

/**
 * @brief A flight over Atlanta with a route between the two given positions.
 *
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
 * @brief A route that can't fit the aircraft's position is not shown; one that can, is.
 */
void test_route_is_checked_against_position() {
    show(routed_flight(36.08f, -115.15f, 34.20f, -118.36f));  // Las Vegas to Burbank
    assert_route_unknown();

    show(routed_flight(33.64f, -84.43f, 41.98f, -87.90f));  // Atlanta to Chicago
    assert_route("AAA", "BBB");
}

/** Asserts the colour of both airport codes. */
static void assert_route_color(uint32_t color) {
    for (lv_obj_t* label : {g_card.origin, g_card.destination}) {
        TEST_ASSERT_TRUE(lv_color_eq(lv_color_hex(color), lv_obj_get_style_text_color(label, LV_PART_MAIN)));
    }
}

/**
 * @brief A route the aircraft is flying away from is still shown, but in red; the next good
 *        route is back in the normal colour.
 */
void test_route_against_the_heading_is_red() {
    Flight f = routed_flight(33.64f, -84.43f, 41.98f, -87.90f);  // Atlanta to Chicago
    f.latitude_deg = 37.8;  // halfway, far from both airports
    f.longitude_deg = -86.2;

    f.heading_deg = 160.0f;  // back toward Atlanta
    show(f);
    assert_route("AAA", "BBB");
    assert_route_color(theme::kDoubtful);

    f.heading_deg = 340.0f;
    show(f);
    assert_route_color(theme::kText);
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

/** The "Private: ..." line for @p owner. */
static void assert_private(const char* owner) {
    char expected[kTextSize];
    snprintf(expected, sizeof(expected), strings::kPrivateOwnerFmt, owner);
    assert_label(g_card.airline, expected);
}

/**
 * @brief With no airline, the line shows the registered owner; an airline name wins over it.
 */
void test_private_owner_replaces_missing_airline() {
    show(private_flight());
    assert_private("Example Aviation LLC");

    Flight with_airline = private_flight();
    strncpy(with_airline.route.airline, "Delta Air Lines", sizeof(with_airline.route.airline) - 1);
    show(with_airline);
    assert_label(g_card.airline, "Delta Air Lines");
}

/**
 * @brief Until the route lookup is answered, an airline flight must not be called private,
 *        unless there is no callsign to look up.
 */
void test_private_only_once_certain() {
    Flight f = private_flight();
    f.route.checked = false;
    show(f);
    assert_label(g_card.airline, "");

    f.callsign[0] = '\0';
    show(f);
    assert_private("Example Aviation LLC");
}

/**
 * @brief No airline and no owner leaves the line blank, not "Private: ".
 */
void test_no_owner_leaves_line_blank() {
    Flight f = private_flight();
    f.aircraft.owner[0] = '\0';

    show(f);

    assert_label(g_card.airline, "");
}

/**
 * @brief The aircraft type is shown on the left of its row, the counter on the right.
 */
void test_shows_aircraft_type() {
    show(private_flight());
    assert_label(g_card.aircraft, "Cirrus SR22T");
    TEST_ASSERT_TRUE(area_of(g_card.aircraft).x1 < area_of(g_card.position).x1);
    TEST_ASSERT_TRUE(area_of(g_card.aircraft).y2 < area_of(g_card.gear).y1);

    show(sample_flight());
    assert_label(g_card.aircraft, "");
}

/** The longest owner name the flight struct holds (32 characters), with wide letters. */
static const char* const kLongOwner = "Wwwwww Example Aviation Group LL";

/**
 * @brief The longest owner name is shown in full, on up to two lines.
 */
void test_longest_owner_is_shown_in_full() {
    Flight f = private_flight();
    strncpy(f.aircraft.owner, kLongOwner, sizeof(f.aircraft.owner) - 1);

    show(f);

    assert_private(kLongOwner);
}

/**
 * @brief A short line after a long one goes back to a single line in the normal size.
 */
void test_airline_line_shrinks_again() {
    Flight f = private_flight();
    strncpy(f.aircraft.owner, kLongOwner, sizeof(f.aircraft.owner) - 1);
    show(f);
    strncpy(f.route.airline, "Delta", sizeof(f.route.airline) - 1);
    show(f);
    lv_obj_update_layout(g_card.root);

    TEST_ASSERT_EQUAL_PTR(&lv_font_montserrat_20, font_of(g_card.airline));
    TEST_ASSERT_EQUAL_INT32(lv_font_get_line_height(&lv_font_montserrat_20), lv_obj_get_height(g_card.airline));
}

/**
 * @brief The bottom row: gear lower left, location in the middle, tap hint lower right.
 */
void test_bottom_row_positions() {
    flight_card_set_location(g_card, "ATL airport");
    show(sample_flight());

    const lv_area_t gear = area_of(g_card.gear);
    const lv_area_t pin = area_of(g_card.pin);
    const lv_area_t location = area_of(g_card.location);
    const lv_area_t hint = area_of(g_card.hint);

    assert_label(g_card.location, "ATL airport");
    assert_label(g_card.hint, strings::kTapForNext);
    TEST_ASSERT_TRUE(gear.x1 < platform_cfg::kDisplayWidth / 8);
    TEST_ASSERT_TRUE(hint.x2 >= platform_cfg::kDisplayWidth * 7 / 8);
    TEST_ASSERT_TRUE(gear.y2 >= platform_cfg::kDisplayHeight * 7 / 8);
    TEST_ASSERT_TRUE(gear.x2 < pin.x1);
    TEST_ASSERT_TRUE(pin.x2 < location.x1);
    TEST_ASSERT_TRUE(location.x2 < hint.x1);
    // The pin and name together are centred on the screen.
    TEST_ASSERT_INT32_WITHIN(2, platform_cfg::kDisplayWidth / 2, (pin.x1 + location.x2) / 2);
}

/**
 * @brief A long location name is cut short rather than running into the gear or the hint.
 */
void test_long_location_name_stays_in_the_middle() {
    flight_card_set_location(g_card, "A very long name for a place to watch planes from");
    show(sample_flight());

    TEST_ASSERT_TRUE(area_of(g_card.gear).x2 < area_of(g_card.pin).x1);
    TEST_ASSERT_TRUE(area_of(g_card.location).x2 < area_of(g_card.hint).x1);
}

/**
 * @brief With long values, everything is fully on screen and nothing overlaps.
 *
 * @param width   Screen width of the card under test.
 * @param height  Screen height of the card under test.
 */
static void assert_crowded_card_fits(int32_t width, int32_t height) {
    flight_card_set_location(g_card, "Foxy Example House");
    Flight f = crowded_flight();
    flight_card_show(g_card, f, 29.9, kNorthWestDeg, 63, 64);
    // Then again with the two-line private owner, the tallest header.
    Flight owner = f;
    owner.route.airline[0] = '\0';
    owner.route.checked = true;
    strncpy(owner.aircraft.owner, kLongOwner, sizeof(owner.aircraft.owner) - 1);

    for (const Flight& flight : {f, owner}) {
        flight_card_show(g_card, flight, 29.9, kNorthWestDeg, 63, 64);
        lv_obj_t* widgets[] = {g_card.callsign, g_card.airline,     g_card.badge,    g_card.origin,
                               g_card.plane,    g_card.destination, g_card.altitude, g_card.speed,
                               g_card.heading,  g_card.heading_arrow, g_card.aircraft, g_card.position,
                               g_card.gear,     g_card.pin,         g_card.location, g_card.hint};
        constexpr size_t kCount = sizeof(widgets) / sizeof(widgets[0]);
        lv_area_t areas[kCount];
        for (size_t i = 0; i < kCount; ++i) {
            areas[i] = area_of(widgets[i]);
            TEST_ASSERT_TRUE(areas[i].x1 >= 0 && areas[i].y1 >= 0);
            TEST_ASSERT_TRUE(areas[i].x2 < width);
            TEST_ASSERT_TRUE(areas[i].y2 < height);
            for (size_t j = 0; j < i; ++j) {
                const bool apart = areas[i].x2 < areas[j].x1 || areas[j].x2 < areas[i].x1 ||
                                   areas[i].y2 < areas[j].y1 || areas[j].y2 < areas[i].y1;
                TEST_ASSERT_TRUE(apart);
            }
        }
    }
}

/** The crowded card fits the CYD's screen. */
void test_crowded_card_fits_small_screen() {
    assert_crowded_card_fits(platform_cfg::kDisplayWidth, platform_cfg::kDisplayHeight);
}

/** The crowded card fits the large screen. */
void test_crowded_card_fits_large_screen() {
    use_large_screen();
    assert_crowded_card_fits(platform_cfg::kLargeDisplayWidth, platform_cfg::kLargeDisplayHeight);
}

/** Recursively asserts that only the gear and moon take taps away from the card. */
static void assert_only_gear_clickable(lv_obj_t* obj) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* child = lv_obj_get_child(obj, i);
        TEST_ASSERT_EQUAL(child == g_card.gear || child == g_card.moon, lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE));
        assert_only_gear_clickable(child);
    }
}

/**
 * @brief A tap anywhere but the gear must reach the root.
 */
void test_only_the_gear_takes_its_own_taps() {
    TEST_ASSERT_TRUE(lv_obj_has_flag(g_card.root, LV_OBJ_FLAG_CLICKABLE));
    assert_only_gear_clickable(g_card.root);
}

/**
 * @brief With no flights: the message, and the bottom row without "Tap for next". The next
 *        flight brings everything back.
 */
void test_empty_state() {
    flight_card_set_location(g_card, "ATL airport");
    show(sample_flight());

    flight_card_show_empty(g_card);

    assert_label(g_card.callsign, strings::kNoFlights);
    assert_label(g_card.airline, "");
    assert_label(g_card.hint, "");
    lv_obj_t* gone[] = {g_card.badge, g_card.route_tile, g_card.stats, g_card.details};
    for (lv_obj_t* widget : gone) {
        TEST_ASSERT_TRUE(is_hidden(widget));
    }
    TEST_ASSERT_FALSE(is_hidden(g_card.gear));
    TEST_ASSERT_FALSE(is_hidden(g_card.pin));
    assert_label(g_card.location, "ATL airport");
    // The message is in the large title font; it must be shown in full and on screen.
    TEST_ASSERT_TRUE(area_of(g_card.callsign).x2 < platform_cfg::kDisplayWidth);
    // The bottom row stays at the bottom even with little above it.
    TEST_ASSERT_TRUE(area_of(g_card.gear).y2 >= platform_cfg::kDisplayHeight * 7 / 8);

    show(sample_flight());
    for (lv_obj_t* widget : gone) {
        TEST_ASSERT_FALSE(is_hidden(widget));
    }
    assert_label(g_card.callsign, "DAL1132");
}

/** With miles chosen, the badge converts the distance and says "mi". */
void test_badge_in_miles() {
    flight_card_set_units(g_card, true);

    flight_card_show(g_card, sample_flight(), 16.09344, kNorthWestDeg, 0, 1);

    TEST_ASSERT_EQUAL_STRING("10.0", lv_label_get_text(g_card.distance));
    TEST_ASSERT_EQUAL_STRING("mi NW", lv_label_get_text(g_card.distance_unit));
}

/** A warning takes the hint's place and survives the next card; "" brings the hint back. */
void test_warning_replaces_hint() {
    show(sample_flight());

    flight_card_set_warning(g_card, strings::kOffline);
    assert_label(g_card.hint, strings::kOffline);
    show(sample_flight());
    assert_label(g_card.hint, strings::kOffline);

    flight_card_set_warning(g_card, "");
    assert_label(g_card.hint, strings::kTapForNext);
}

/** @brief Santa uses the same card: made-up names and numbers, and a reindeer for the plane. */
void test_santa_uses_the_flight_card() {
    const SantaStatus status{SantaLeg::kInbound, 0.5, 3000.0, 3000.0, 36000, 562, 1000};
    flight_card_show_santa(g_card, status, "SAM", 0, 3);
    TEST_ASSERT_EQUAL_STRING(strings::kSantaCallsign, lv_label_get_text(g_card.callsign));
    TEST_ASSERT_EQUAL_STRING(strings::kSantaAirline, lv_label_get_text(g_card.airline));
    TEST_ASSERT_EQUAL_STRING("NPL", lv_label_get_text(g_card.origin));
    TEST_ASSERT_EQUAL_STRING("SAM", lv_label_get_text(g_card.destination));
    TEST_ASSERT_EQUAL_STRING(strings::kSantaAircraft, lv_label_get_text(g_card.aircraft));
    TEST_ASSERT_FALSE(lv_obj_has_flag(g_card.reindeer, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_TRUE(lv_obj_has_flag(g_card.plane, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_FALSE(lv_obj_has_flag(g_card.origin, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_TRUE(lv_obj_has_flag(g_card.route_unknown, LV_OBJ_FLAG_HIDDEN));

    Flight flight{};
    flight.route.known = true;
    strcpy(flight.route.origin_iata, "ATL");
    strcpy(flight.route.destination_iata, "ORD");
    flight_card_show(g_card, flight, 1.0, 0.0, 1, 3);  // an ordinary flight gets its plane back
    TEST_ASSERT_TRUE(lv_obj_has_flag(g_card.reindeer, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_FALSE(lv_obj_has_flag(g_card.plane, LV_OBJ_FLAG_HIDDEN));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_santa_uses_the_flight_card);
    RUN_TEST(test_create_builds_all_widgets);
    RUN_TEST(test_night_sky_colors);
    RUN_TEST(test_small_screen_fonts);
    RUN_TEST(test_large_screen_fonts);
    RUN_TEST(test_show_callsign);
    RUN_TEST(test_badge_shows_distance_and_direction);
    RUN_TEST(test_badge_is_top_right);
    RUN_TEST(test_show_tile_values);
    RUN_TEST(test_tiles_share_a_row);
    RUN_TEST(test_show_unknown_values);
    RUN_TEST(test_show_position);
    RUN_TEST(test_show_airline_and_route);
    RUN_TEST(test_missing_or_half_route_says_unknown);
    RUN_TEST(test_route_is_checked_against_position);
    RUN_TEST(test_route_against_the_heading_is_red);
    RUN_TEST(test_private_owner_replaces_missing_airline);
    RUN_TEST(test_private_only_once_certain);
    RUN_TEST(test_no_owner_leaves_line_blank);
    RUN_TEST(test_shows_aircraft_type);
    RUN_TEST(test_longest_owner_is_shown_in_full);
    RUN_TEST(test_airline_line_shrinks_again);
    RUN_TEST(test_bottom_row_positions);
    RUN_TEST(test_long_location_name_stays_in_the_middle);
    RUN_TEST(test_crowded_card_fits_small_screen);
    RUN_TEST(test_crowded_card_fits_large_screen);
    RUN_TEST(test_only_the_gear_takes_its_own_taps);
    RUN_TEST(test_empty_state);
    RUN_TEST(test_warning_replaces_hint);
    RUN_TEST(test_badge_in_miles);
    return UNITY_END();
}
