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
    TEST_ASSERT_EQUAL_STRING("ATL", g_route.destination_iata);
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
}

/**
 * @brief Null pointers are rejected, not dereferenced.
 */
void test_null_arguments_fail() {
    TEST_ASSERT_FALSE(parse_adsbdb_route(nullptr, 0, &g_route));
    TEST_ASSERT_FALSE(parse_adsbdb_route("{}", 2, nullptr));
}

/**
 * @brief A real aircraft record gives "maker model" and the registered owner.
 */
void test_parses_aircraft() {
    load("adsbdb_aircraft_adecb6.json");
    AircraftInfo info;

    TEST_ASSERT_TRUE(parse_adsbdb_aircraft(g_json, g_len, &info));

    TEST_ASSERT_TRUE(info.known);
    TEST_ASSERT_EQUAL_STRING("Boeing 717 2BD", info.type);
    TEST_ASSERT_EQUAL_STRING("Delta Air Lines", info.owner);
}

/**
 * @brief When maker and model don't both fit, the model alone is kept.
 */
void test_long_maker_is_dropped() {
    const char kJson[] = R"({"response":{"aircraft":{"manufacturer":"Raytheon Aircraft Company",)"
                         R"("type":"King Air B200","registered_owner":null}}})";
    AircraftInfo info;

    TEST_ASSERT_TRUE(parse_adsbdb_aircraft(kJson, strlen(kJson), &info));

    TEST_ASSERT_EQUAL_STRING("King Air B200", info.type);
    TEST_ASSERT_EQUAL_STRING("", info.owner);
}

/**
 * @brief "unknown aircraft" is not a record: false, and the output is cleared.
 */
void test_unknown_aircraft_is_not_a_record() {
    const char kJson[] = R"({"response":"unknown aircraft"})";
    AircraftInfo info;
    memset(&info, 0xFF, sizeof(info));

    TEST_ASSERT_FALSE(parse_adsbdb_aircraft(kJson, strlen(kJson), &info));

    TEST_ASSERT_FALSE(info.known);
    TEST_ASSERT_EQUAL_STRING("", info.type);
}

/**
 * @brief Both airports' positions are read, for the route check.
 */
void test_parses_airport_positions() {
    load("adsbdb_callsign_dal1132.json");

    TEST_ASSERT_TRUE(parse_adsbdb_route(g_json, g_len, &g_route));

    TEST_ASSERT_TRUE(g_route.has_airports);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.3643f, g_route.origin_lat_deg);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -71.0052f, g_route.origin_lon_deg);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 33.6367f, g_route.destination_lat_deg);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -84.4281f, g_route.destination_lon_deg);
}

/**
 * @brief An airport without coordinates means the route can't be checked.
 */
void test_missing_position_means_no_airports() {
    const char kJson[] = R"({"response":{"flightroute":{"origin":{"iata_code":"AAA","latitude":1.0,)"
                         R"("longitude":2.0},"destination":{"iata_code":"BBB"}}}})";

    TEST_ASSERT_TRUE(parse_adsbdb_route(kJson, strlen(kJson), &g_route));

    TEST_ASSERT_FALSE(g_route.has_airports);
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
    RUN_TEST(test_parses_aircraft);
    RUN_TEST(test_parses_airport_positions);
    RUN_TEST(test_missing_position_means_no_airports);
    RUN_TEST(test_long_maker_is_dropped);
    RUN_TEST(test_unknown_aircraft_is_not_a_record);
    return UNITY_END();
}
