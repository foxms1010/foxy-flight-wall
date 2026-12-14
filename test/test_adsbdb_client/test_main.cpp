// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for AdsbdbClient: the requests it builds and how it reads every kind of
 *        answer, against a scripted HTTP client.
 */
#include <unity.h>

#include <cstring>  // memset

#include "app/adsbdb_client.h"
#include "app/flight.h"
#include "platform/fake/fake_http_client.h"

/** An airline answer, as adsbdb sends it. */
constexpr const char* kAirlineBody =
    R"({"response":[{"name":"Delta Air Lines","icao":"DAL","iata":"DL","callsign":"DELTA"}]})";

static FakeHttpClient g_http;
static AirlineInfo g_airline;

void setUp() {
    g_http = FakeHttpClient{};
    memset(&g_airline, 0x55, sizeof(g_airline));  // so a field the client forgets to clear shows up
}

void tearDown() {}

/**
 * @brief A known airline code gives the name, with a plain GET and no key.
 */
void test_airline_found() {
    g_http.enqueue(200, kAirlineBody);
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFound == client.lookup_airline("DAL", &g_airline));

    TEST_ASSERT_EQUAL_STRING("Delta Air Lines", g_airline.name);
    TEST_ASSERT_TRUE(g_http.request(0).method == HttpMethod::kGet);
    TEST_ASSERT_EQUAL_STRING("https://api.adsbdb.com/v0/airline/DAL", g_http.request(0).url);
    TEST_ASSERT_EQUAL_STRING("", g_http.request(0).bearer);
}

/**
 * @brief 404 and 400 are definite answers, with the name cleared.
 */
void test_airline_unknown() {
    g_http.enqueue(404, R"({"response":"unknown airline"})");
    g_http.enqueue(400, R"({"response":"invalid airline code"})");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("QQQ", &g_airline));
    TEST_ASSERT_EQUAL_STRING("", g_airline.name);
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("QQQ", &g_airline));
}

/**
 * @brief Server errors, no network, garbled, cut-off and empty replies are retried later.
 */
void test_airline_failures() {
    g_http.enqueue(503, "Service Unavailable");
    g_http.enqueue_transport_failure();
    g_http.enqueue(200, R"({"response":[{"name":"Del)");
    g_http.enqueue(200, kAirlineBody, /*truncated=*/true);
    g_http.enqueue(200, R"({"response":[]})");
    AdsbdbClient client(g_http);

    for (int i = 0; i < 5; ++i) {
        TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup_airline("DAL", &g_airline));
    }
}

/**
 * @brief Anything but 3 capital letters is never put in a URL.
 */
void test_bad_airline_code_makes_no_request() {
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("", &g_airline));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("DA", &g_airline));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("DAL1", &g_airline));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline("A/B", &g_airline));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_airline(nullptr, &g_airline));
    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief An aircraft is looked up by its ICAO 24-bit address.
 */
void test_aircraft_found() {
    g_http.enqueue(200, R"({"response":{"aircraft":{"manufacturer":"Cirrus","type":"SR22T",)"
                        R"("registered_owner":"Example Aviation LLC"}}})");
    AdsbdbClient client(g_http);
    AircraftInfo info{};

    TEST_ASSERT_TRUE(LookupResult::kFound == client.lookup_aircraft("adecb6", &info));

    TEST_ASSERT_EQUAL_STRING("Cirrus SR22T", info.type);
    TEST_ASSERT_EQUAL_STRING("https://api.adsbdb.com/v0/aircraft/adecb6", g_http.request(0).url);
}

/**
 * @brief An aircraft adsbdb doesn't know is a definite answer; a server error is not.
 */
void test_aircraft_unknown_and_failed() {
    g_http.enqueue(404, R"({"response":"unknown aircraft"})");
    g_http.enqueue(503, "Service Unavailable");
    AdsbdbClient client(g_http);
    AircraftInfo info{};

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_aircraft("ffffff", &info));
    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup_aircraft("ffffff", &info));
    TEST_ASSERT_FALSE(info.known);
}

/**
 * @brief Anything that isn't 6 hex digits is never put in a URL.
 */
void test_bad_address_makes_no_request() {
    AdsbdbClient client(g_http);
    AircraftInfo info{};

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_aircraft("", &info));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_aircraft("a/b?c=", &info));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_aircraft("adecb6a", &info));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup_aircraft(nullptr, &info));
    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_airline_found);
    RUN_TEST(test_airline_unknown);
    RUN_TEST(test_airline_failures);
    RUN_TEST(test_bad_airline_code_makes_no_request);
    RUN_TEST(test_aircraft_found);
    RUN_TEST(test_aircraft_unknown_and_failed);
    RUN_TEST(test_bad_address_makes_no_request);
    return UNITY_END();
}
