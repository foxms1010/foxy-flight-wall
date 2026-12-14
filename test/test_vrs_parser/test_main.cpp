// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for parse_vrs_route(): a VRS standing-data route file -> RouteRecord.
 */
#include <unity.h>

#include <cstdio>   // fopen, fread
#include <cstring>  // memset, strlen

#include "app/route_record.h"
#include "app/vrs_parser.h"

static char g_json[2048];    ///< Fixture text.
static RouteRecord g_record;  ///< Output record.

void setUp() { memset(&g_record, 0x55, sizeof(g_record)); }

void tearDown() {}

/**
 * @brief Parses a literal.
 *
 * @param json  Null-terminated JSON.
 * @return What parse_vrs_route() returned.
 */
static bool parse(const char* json) { return parse_vrs_route(json, strlen(json), &g_record); }

/**
 * @brief The saved DAL2334 file gives Atlanta then Buffalo, with positions.
 */
void test_parses_two_stops() {
    FILE* f = fopen("test/fixtures/vrs_route_dal2334.json", "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "fixture not found; are tests running from the project folder?");
    const size_t n = fread(g_json, 1, sizeof(g_json) - 1, f);
    g_json[n] = '\0';
    fclose(f);

    TEST_ASSERT_TRUE(parse(g_json));

    TEST_ASSERT_EQUAL_UINT8(2, g_record.stop_count);
    TEST_ASSERT_EQUAL_STRING("ATL", g_record.stops[0].iata);
    TEST_ASSERT_EQUAL_STRING("BUF", g_record.stops[1].iata);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 33.6367f, g_record.stops[0].lat_deg);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -78.7322f, g_record.stops[1].lon_deg);
}

/**
 * @brief A multi-stop route keeps every stop in order.
 */
void test_parses_several_stops() {
    TEST_ASSERT_TRUE(parse(R"({"_airports":[{"iata":"AAA","lat":1,"lon":2},{"iata":"BBB","lat":3,"lon":4},)"
                           R"({"iata":"AAA","lat":1,"lon":2}]})"));

    TEST_ASSERT_EQUAL_UINT8(3, g_record.stop_count);
    TEST_ASSERT_EQUAL_STRING("BBB", g_record.stops[1].iata);
    TEST_ASSERT_EQUAL_STRING("AAA", g_record.stops[2].iata);
}

/**
 * @brief A route with more stops than can be held is read as "no usable stops", not cut short.
 */
void test_too_many_stops_gives_none() {
    TEST_ASSERT_TRUE(parse(R"({"_airports":[{"iata":"A","lat":1,"lon":1},{"iata":"B","lat":2,"lon":2},)"
                           R"({"iata":"C","lat":3,"lon":3},{"iata":"D","lat":4,"lon":4},)"
                           R"({"iata":"E","lat":5,"lon":5}]})"));

    TEST_ASSERT_EQUAL_UINT8(0, g_record.stop_count);
}

/**
 * @brief Without a position a leg can't be checked, so the route is not used.
 */
void test_missing_position_gives_none() {
    TEST_ASSERT_TRUE(parse(R"({"_airports":[{"iata":"AAA","lat":1,"lon":2},{"iata":"BBB"}]})"));

    TEST_ASSERT_EQUAL_UINT8(0, g_record.stop_count);
}

/**
 * @brief An airport without an IATA code is kept with an empty one.
 */
void test_missing_code_is_empty() {
    TEST_ASSERT_TRUE(parse(R"({"_airports":[{"iata":"AAA","lat":1,"lon":2},{"lat":3,"lon":4}]})"));

    TEST_ASSERT_EQUAL_UINT8(2, g_record.stop_count);
    TEST_ASSERT_EQUAL_STRING("", g_record.stops[1].iata);
}

/**
 * @brief Anything that isn't a route file fails, and leaves the record empty.
 */
void test_not_a_route_fails() {
    TEST_ASSERT_FALSE(parse("<html>Not Found</html>"));
    TEST_ASSERT_FALSE(parse("{}"));
    TEST_ASSERT_FALSE(parse(R"({"_airports":[{"iata":"AA)"));
    TEST_ASSERT_EQUAL_UINT8(0, g_record.stop_count);
    TEST_ASSERT_FALSE(parse_vrs_route(nullptr, 0, &g_record));
    TEST_ASSERT_FALSE(parse_vrs_route("{}", 2, nullptr));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_parses_two_stops);
    RUN_TEST(test_parses_several_stops);
    RUN_TEST(test_too_many_stops_gives_none);
    RUN_TEST(test_missing_position_gives_none);
    RUN_TEST(test_missing_code_is_empty);
    RUN_TEST(test_not_a_route_fails);
    return UNITY_END();
}
