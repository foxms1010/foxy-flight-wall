// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for parse_opensky_states(), mostly against a saved real response.
 *
 * Fixture: test/fixtures/opensky_states_atl.json, an OpenSky /api/states/all response for a box
 * around Atlanta airport (76 aircraft). The expected values below are copied from that file.
 */
#include <unity.h>

#include <cmath>    // std::isnan
#include <cstdio>   // fopen, fread
#include <cstring>  // strlen, memset

#include "app/flight.h"
#include "app/opensky_parser.h"

/** Fixture path, relative to the project folder (PlatformIO runs native tests from there). */
static const char* const kFixturePath = "test/fixtures/opensky_states_atl.json";

/** Number of aircraft in the fixture's "states" array. */
constexpr size_t kFixtureStateCount = 76;

/** Room for the fixture's JSON, with margin. The file is about 10 KB. */
constexpr size_t kFixtureBufSize = 32 * 1024;

/** Room for every flight in the fixture plus one spare, to detect writes past the end. */
constexpr size_t kMaxFlights = kFixtureStateCount + 1;

/** Tolerance when comparing floats parsed from JSON text. */
constexpr float kFloatTolerance = 0.01f;

static char g_json[kFixtureBufSize];  ///< Fixture contents, loaded by setUp().
static size_t g_json_len = 0;         ///< Bytes of g_json in use.
static Flight g_flights[kMaxFlights]; ///< Parser output for the current test.

/**
 * @brief Runs before every test: loads the fixture and clears the output array.
 *
 * Fails the test (rather than crashing) if the fixture can't be read.
 */
void setUp() {
    memset(g_flights, 0, sizeof(g_flights));
    g_json_len = 0;
    FILE* f = fopen(kFixturePath, "rb");  // binary mode: read the bytes exactly as saved
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "fixture not found; are tests running from the project folder?");
    g_json_len = fread(g_json, 1, sizeof(g_json), f);
    fclose(f);
    TEST_ASSERT_TRUE_MESSAGE(g_json_len < sizeof(g_json), "fixture larger than kFixtureBufSize");
    return;
}

/**
 * @brief Runs after every test. Nothing to clean up; state is reset in setUp().
 */
void tearDown() {
    return;
}

/**
 * @brief Every entry in the fixture becomes a flight.
 */
void test_parses_every_state() {
    TEST_ASSERT_EQUAL_size_t(kFixtureStateCount, parse_opensky_states(g_json, g_json_len, g_flights, kMaxFlights));
}

/**
 * @brief An airborne entry's fields land in the right struct members, with the callsign trimmed.
 *
 * The fixture's second entry is
 * ["adecb6","DAL1132 ","United States",…,-84.6158,33.5715,3672.84,false,213.27,43.24,…].
 */
void test_reads_airborne_fields() {
    TEST_ASSERT_TRUE(parse_opensky_states(g_json, g_json_len, g_flights, kMaxFlights) > 1);
    const Flight& f = g_flights[1];

    TEST_ASSERT_EQUAL_STRING("adecb6", f.icao24);
    TEST_ASSERT_EQUAL_STRING("DAL1132", f.callsign);  // OpenSky pads to 8 characters with spaces
    TEST_ASSERT_EQUAL_STRING("United States", f.origin_country);
    // Unity's double asserts are off by default; float precision (~1 m here) is plenty.
    TEST_ASSERT_FLOAT_WITHIN(kFloatTolerance, 33.5715f, static_cast<float>(f.latitude_deg));
    TEST_ASSERT_FLOAT_WITHIN(kFloatTolerance, -84.6158f, static_cast<float>(f.longitude_deg));  // OpenSky sends longitude first
    TEST_ASSERT_FLOAT_WITHIN(kFloatTolerance, 3672.84f, f.baro_altitude_m);
    TEST_ASSERT_FLOAT_WITHIN(kFloatTolerance, 213.27f, f.velocity_mps);
    TEST_ASSERT_FLOAT_WITHIN(kFloatTolerance, 43.24f, f.heading_deg);
    TEST_ASSERT_FALSE(f.on_ground);
}

/**
 * @brief A `null` altitude (the fixture's first entry, on the ground) becomes NaN.
 */
void test_null_altitude_becomes_nan() {
    TEST_ASSERT_TRUE(parse_opensky_states(g_json, g_json_len, g_flights, kMaxFlights) > 0);
    const Flight& f = g_flights[0];

    TEST_ASSERT_EQUAL_STRING("DAL3244", f.callsign);
    TEST_ASSERT_TRUE(f.on_ground);
    TEST_ASSERT_TRUE(std::isnan(f.baro_altitude_m));
}

/**
 * @brief The parser writes at most max_flights entries and leaves the rest of the array alone.
 */
void test_stops_at_max_flights() {
    constexpr size_t kLimit = 10;
    constexpr char kMarker[] = "MARKER";  // shorter than kCallsignSize, so it fits
    strcpy(g_flights[kLimit].callsign, kMarker);

    TEST_ASSERT_EQUAL_size_t(kLimit, parse_opensky_states(g_json, g_json_len, g_flights, kLimit));

    TEST_ASSERT_EQUAL_STRING(kMarker, g_flights[kLimit].callsign);  // untouched
}

/**
 * @brief "states": null (OpenSky's answer for an empty area) gives zero flights.
 */
void test_null_states_gives_zero() {
    const char kJson[] = R"({"time":1796003081,"states":null})";

    TEST_ASSERT_EQUAL_size_t(0, parse_opensky_states(kJson, strlen(kJson), g_flights, kMaxFlights));
}

/**
 * @brief Malformed JSON (here, a truncated response) gives zero flights instead of crashing.
 */
void test_malformed_json_gives_zero() {
    const char kJson[] = R"({"time":1796003081,"states":[["adecb6","DAL1132 ")";

    TEST_ASSERT_EQUAL_size_t(0, parse_opensky_states(kJson, strlen(kJson), g_flights, kMaxFlights));
}

/**
 * @brief An entry that isn't a full state array is skipped; valid entries around it still count.
 */
void test_skips_malformed_entries() {
    const char kJson[] = R"({"time":1,"states":[
        "not an array",
        ["abc123","TEST1   ","Testland",1,1,1.5,2.5,100.0,false,50.0,90.0,0,null,100.0,"1234",false,0],
        ["tooshort"]
    ]})";

    TEST_ASSERT_EQUAL_size_t(1, parse_opensky_states(kJson, strlen(kJson), g_flights, kMaxFlights));
    TEST_ASSERT_EQUAL_STRING("TEST1", g_flights[0].callsign);
}

/**
 * @brief try_parse tells a broken response apart from an empty one.
 */
void test_try_parse_distinguishes_malformed_from_empty() {
    const char kEmpty[] = R"({"time":1,"states":null})";
    const char kBroken[] = R"({"time":1,"states":[["abc)";
    size_t count = 99;

    TEST_ASSERT_TRUE(try_parse_opensky_states(kEmpty, strlen(kEmpty), g_flights, kMaxFlights, &count));
    TEST_ASSERT_EQUAL_size_t(0, count);

    TEST_ASSERT_FALSE(try_parse_opensky_states(kBroken, strlen(kBroken), g_flights, kMaxFlights, &count));
    TEST_ASSERT_EQUAL_size_t(0, count);
}

/**
 * @brief try_parse reports success and the full count for the saved response.
 */
void test_try_parse_reads_fixture() {
    size_t count = 0;

    TEST_ASSERT_TRUE(try_parse_opensky_states(g_json, g_json_len, g_flights, kMaxFlights, &count));
    TEST_ASSERT_EQUAL_size_t(kFixtureStateCount, count);
}

/**
 * @brief Parsed flights start with no route, even if the output array held old data.
 *
 * The array is filled with 0xFF first, so a field the parser forgets to reset reads as "true"
 * or garbage text instead of passing by luck on zeroed memory.
 */
void test_parsed_flights_have_no_route() {
    memset(g_flights, 0xFF, sizeof(g_flights));

    TEST_ASSERT_TRUE(parse_opensky_states(g_json, g_json_len, g_flights, kMaxFlights) > 0);

    TEST_ASSERT_FALSE(g_flights[0].route.known);
    TEST_ASSERT_EQUAL_STRING("", g_flights[0].route.airline);
    TEST_ASSERT_EQUAL_STRING("", g_flights[0].route.origin_iata);
    TEST_ASSERT_EQUAL_STRING("", g_flights[0].route.destination_city);
}

/**
 * @brief Test runner entry point. Each RUN_TEST call is wrapped in setUp() and tearDown().
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_parses_every_state);
    RUN_TEST(test_reads_airborne_fields);
    RUN_TEST(test_null_altitude_becomes_nan);
    RUN_TEST(test_stops_at_max_flights);
    RUN_TEST(test_null_states_gives_zero);
    RUN_TEST(test_malformed_json_gives_zero);
    RUN_TEST(test_skips_malformed_entries);
    RUN_TEST(test_try_parse_distinguishes_malformed_from_empty);
    RUN_TEST(test_try_parse_reads_fixture);
    RUN_TEST(test_parsed_flights_have_no_route);
    return UNITY_END();
}
