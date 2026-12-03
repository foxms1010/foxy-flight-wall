// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for parse_adsbdb_route(), against saved real adsbdb responses.
 *
 * Fixtures (test/fixtures/): a normal airline flight (Delta 1132, Boston to Atlanta), a
 * private flight whose airline is null, and the body adsbdb returns for an unknown callsign.
 */
#include <unity.h>

#include <cstdio>   // fopen, fread
#include <cstring>  // strlen, memset

#include "app/adsbdb_parser.h"
#include "app/flight.h"

/** Room for a fixture's text. They are under 1 KB. */
constexpr size_t kBufSize = 4096;

static char g_json[kBufSize];
static size_t g_len = 0;
static FlightRoute g_route;

/**
 * @brief Loads a fixture into g_json. Fails the test cleanly if it can't be read.
 *
 * @param name  File name inside test/fixtures/.
 */
static void load(const char* name) {
    char path[128];
    snprintf(path, sizeof(path), "test/fixtures/%s", name);
    FILE* f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "fixture not found; are tests running from the project folder?");
    g_len = fread(g_json, 1, sizeof(g_json) - 1, f);
    g_json[g_len] = '\0';
    fclose(f);
}

/** Runs before every test: fills the output with 0xFF so a field the parser forgets to write shows up. */
void setUp() {
    memset(&g_route, 0xFF, sizeof(g_route));
    g_len = 0;
}

void tearDown() {}

/**
 * @brief A normal response fills in the airline and both airports.
 */
void test_parses_full_route() {
    load("adsbdb_callsign_dal1132.json");

    TEST_ASSERT_TRUE(parse_adsbdb_route(g_json, g_len, &g_route));

    TEST_ASSERT_TRUE(g_route.known);
    TEST_ASSERT_EQUAL_STRING("Delta Air Lines", g_route.airline);
    TEST_ASSERT_EQUAL_STRING("BOS", g_route.origin_iata);
    TEST_ASSERT_EQUAL_STRING("Boston", g_route.origin_city);
    TEST_ASSERT_EQUAL_STRING("ATL", g_route.destination_iata);
    TEST_ASSERT_EQUAL_STRING("Atlanta", g_route.destination_city);
}

/**
 * @brief A null airline (private flights) leaves it empty but still gives the route.
 */
void test_null_airline_is_empty() {
    load("adsbdb_callsign_n153cj_no_airline.json");

    TEST_ASSERT_TRUE(parse_adsbdb_route(g_json, g_len, &g_route));

    TEST_ASSERT_TRUE(g_route.known);
    TEST_ASSERT_EQUAL_STRING("", g_route.airline);
    TEST_ASSERT_EQUAL_STRING("BHM", g_route.origin_iata);
    TEST_ASSERT_EQUAL_STRING("TEB", g_route.destination_iata);
}

/**
 * @brief "unknown callsign" is not a route: false, and the output is cleared.
 */
void test_unknown_callsign_is_not_a_route() {
    load("adsbdb_unknown_callsign_404.json");

    TEST_ASSERT_FALSE(parse_adsbdb_route(g_json, g_len, &g_route));

    TEST_ASSERT_FALSE(g_route.known);
    TEST_ASSERT_EQUAL_STRING("", g_route.airline);
    TEST_ASSERT_EQUAL_STRING("", g_route.origin_iata);
}

/**
 * @brief Malformed JSON fails without crashing, and clears the output.
 */
void test_malformed_json_fails() {
    const char kJson[] = R"({"response":{"flightroute":{"airline":{"name":"Del)";

    TEST_ASSERT_FALSE(parse_adsbdb_route(kJson, strlen(kJson), &g_route));

    TEST_ASSERT_FALSE(g_route.known);
}

/**
 * @brief Text longer than a field is cut short, still null-terminated.
 */
void test_long_text_is_truncated() {
    const char kJson[] =
        R"({"response":{"flightroute":{"airline":{"name":"The Extremely Long Airline Name Company Limited"},)"
        R"("origin":{"iata_code":"ABCDEFG","municipality":"A City With A Remarkably Long Municipality Name"},)"
        R"("destination":{"iata_code":"XYZ","municipality":"Short"}}}})";

    TEST_ASSERT_TRUE(parse_adsbdb_route(kJson, strlen(kJson), &g_route));

    TEST_ASSERT_EQUAL_size_t(flight_limits::kAirlineSize - 1, strlen(g_route.airline));
    TEST_ASSERT_EQUAL_size_t(flight_limits::kIataSize - 1, strlen(g_route.origin_iata));
    TEST_ASSERT_EQUAL_size_t(flight_limits::kCitySize - 1, strlen(g_route.origin_city));
    TEST_ASSERT_EQUAL_STRING("XYZ", g_route.destination_iata);
}

/**
 * @brief A flightroute with no airports still counts as a route; the airport fields are empty.
 */
void test_missing_airports_are_empty() {
    const char kJson[] = R"({"response":{"flightroute":{"airline":{"name":"Acme Air"},"origin":null}}})";

    TEST_ASSERT_TRUE(parse_adsbdb_route(kJson, strlen(kJson), &g_route));

    TEST_ASSERT_EQUAL_STRING("Acme Air", g_route.airline);
    TEST_ASSERT_EQUAL_STRING("", g_route.origin_iata);
    TEST_ASSERT_EQUAL_STRING("", g_route.destination_city);
}

/**
 * @brief Null pointers are rejected, not dereferenced.
 */
void test_null_arguments_fail() {
    TEST_ASSERT_FALSE(parse_adsbdb_route(nullptr, 0, &g_route));
    TEST_ASSERT_FALSE(parse_adsbdb_route("{}", 2, nullptr));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_parses_full_route);
    RUN_TEST(test_null_airline_is_empty);
    RUN_TEST(test_unknown_callsign_is_not_a_route);
    RUN_TEST(test_malformed_json_fails);
    RUN_TEST(test_long_text_is_truncated);
    RUN_TEST(test_missing_airports_are_empty);
    RUN_TEST(test_null_arguments_fail);
    return UNITY_END();
}
