// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the adsbdb parsers: airlines and aircraft.
 */
#include <unity.h>

#include <cstdio>   // fopen, fread, snprintf
#include <cstring>  // memset, strlen

#include "app/adsbdb_parser.h"
#include "app/route_record.h"

static char g_json[2048];  ///< Fixture text.
static size_t g_len;       ///< Its length.

/**
 * @brief Loads a fixture into g_json, failing the test cleanly if it is missing.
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

void setUp() {}

void tearDown() {}

/**
 * @brief The airline's name is read from the list adsbdb answers with.
 */
void test_parses_airline() {
    const char kJson[] = R"({"response":[{"name":"Acme Air","icao":"ACM"}]})";
    AirlineInfo airline;

    TEST_ASSERT_TRUE(parse_adsbdb_airline(kJson, strlen(kJson), &airline));

    TEST_ASSERT_EQUAL_STRING("Acme Air", airline.name);
}

/**
 * @brief A long name is cut to fit the field.
 */
void test_long_airline_name_is_cut() {
    const char kJson[] = R"({"response":[{"name":"The Extremely Long Named Airline Company"}]})";
    AirlineInfo airline;

    TEST_ASSERT_TRUE(parse_adsbdb_airline(kJson, strlen(kJson), &airline));

    TEST_ASSERT_EQUAL_size_t(flight_limits::kAirlineSize - 1, strlen(airline.name));
}

/**
 * @brief "unknown airline", an empty list and bad input are not airlines.
 */
void test_not_an_airline() {
    AirlineInfo airline;
    memset(&airline, 0x55, sizeof(airline));

    TEST_ASSERT_FALSE(parse_adsbdb_airline(R"({"response":"unknown airline"})", 30, &airline));
    TEST_ASSERT_EQUAL_STRING("", airline.name);
    TEST_ASSERT_FALSE(parse_adsbdb_airline(R"({"response":[]})", 15, &airline));
    TEST_ASSERT_FALSE(parse_adsbdb_airline(nullptr, 0, &airline));
    TEST_ASSERT_FALSE(parse_adsbdb_airline("{}", 2, nullptr));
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
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_parses_airline);
    RUN_TEST(test_long_airline_name_is_cut);
    RUN_TEST(test_not_an_airline);
    RUN_TEST(test_parses_aircraft);
    RUN_TEST(test_long_maker_is_dropped);
    RUN_TEST(test_unknown_aircraft_is_not_a_record);
    return UNITY_END();
}
