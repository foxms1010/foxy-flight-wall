// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for AdsbdbClient: the request it builds and how it reads every kind of
 *        answer, against a scripted HTTP client and saved adsbdb responses.
 */
#include <unity.h>

#include <cstdio>   // fopen, fread
#include <cstring>  // memset

#include "app/adsbdb_client.h"
#include "app/flight.h"
#include "platform/fake/fake_http_client.h"

static char g_dal[2048];  ///< Saved response for Delta 1132 (found), loaded by setUp().
static FakeHttpClient g_http;
static FlightRoute g_route;

/**
 * @brief Loads a fixture into @p buffer, failing the test cleanly if it is missing.
 *
 * @param name    File name inside test/fixtures/.
 * @param buffer  Where the text goes.
 * @param size    Size of @p buffer.
 */
static void load(const char* name, char* buffer, size_t size) {
    char path[128];
    snprintf(path, sizeof(path), "test/fixtures/%s", name);
    FILE* f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "fixture not found; are tests running from the project folder?");
    const size_t n = fread(buffer, 1, size - 1, f);
    buffer[n] = '\0';
    fclose(f);
}

void setUp() {
    g_http = FakeHttpClient{};
    memset(&g_route, 0xFF, sizeof(g_route));  // 0xFF so a field the client forgets to clear shows up
    load("adsbdb_callsign_dal1132.json", g_dal, sizeof(g_dal));
}

void tearDown() {}

/**
 * @brief A known callsign gives the route, and the request is a plain GET of the right URL.
 */
void test_found() {
    g_http.enqueue(200, g_dal);
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFound == client.lookup("DAL1132", &g_route));

    TEST_ASSERT_TRUE(g_route.known);
    TEST_ASSERT_EQUAL_STRING("Delta Air Lines", g_route.airline);
    TEST_ASSERT_EQUAL_STRING("BOS", g_route.origin_iata);
    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());
    TEST_ASSERT_TRUE(g_http.request(0).method == HttpMethod::kGet);
    TEST_ASSERT_EQUAL_STRING("https://api.adsbdb.com/v0/callsign/DAL1132", g_http.request(0).url);
    TEST_ASSERT_EQUAL_STRING("", g_http.request(0).bearer);  // adsbdb needs no key
}

/**
 * @brief A 404 ("unknown callsign") is a definite answer: kUnknown, with the route cleared.
 */
void test_404_is_unknown() {
    g_http.enqueue(404, R"({"response":"unknown callsign"})");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("ZZZ9999", &g_route));

    TEST_ASSERT_FALSE(g_route.known);
}

/**
 * @brief A 400 ("invalid callsign") is also a definite answer.
 */
void test_400_is_unknown() {
    g_http.enqueue(400, R"({"response":"invalid callsign: X"})");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("X", &g_route));
}

/**
 * @brief A server error is a failure, to be retried later, not remembered as "unknown".
 */
void test_server_error_is_failure() {
    g_http.enqueue(503, "Service Unavailable");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL1132", &g_route));
    TEST_ASSERT_FALSE(g_route.known);
}

/**
 * @brief No network at all is a failure.
 */
void test_no_network_is_failure() {
    g_http.enqueue_transport_failure();
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL1132", &g_route));
}

/**
 * @brief A 200 reply that isn't valid JSON is a failure.
 */
void test_garbled_reply_is_failure() {
    g_http.enqueue(200, R"({"response":{"flightroute":{"airline":{"name":"Del)");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL1132", &g_route));
}

/**
 * @brief A reply cut off by the buffer limit is a failure.
 */
void test_truncated_reply_is_failure() {
    g_http.enqueue(200, g_dal, /*truncated=*/true);
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL1132", &g_route));
}

/**
 * @brief A 200 reply that holds no route is a failure to retry, not a remembered "unknown".
 *
 * adsbdb says "unknown" with a 404, so a 200 without a route is unexpected; guessing "unknown"
 * could hide a real flight's route for hours, while a retry costs one request.
 */
void test_200_without_route_is_failure() {
    g_http.enqueue(200, R"({"response":"unknown callsign"})");
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("ZZZ9999", &g_route));
}

/**
 * @brief Callsigns that can't be real are answered "unknown" without touching the network.
 *
 * Besides saving a request, this keeps odd characters (spaces, slashes, '?') out of the URL.
 */
void test_invalid_callsigns_make_no_request() {
    AdsbdbClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("", &g_route));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("BAD CALL", &g_route));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("A/B", &g_route));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("DAL1132?x=1", &g_route));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("TOOLONGCALL", &g_route));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup(nullptr, &g_route));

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
    RUN_TEST(test_found);
    RUN_TEST(test_404_is_unknown);
    RUN_TEST(test_400_is_unknown);
    RUN_TEST(test_server_error_is_failure);
    RUN_TEST(test_no_network_is_failure);
    RUN_TEST(test_garbled_reply_is_failure);
    RUN_TEST(test_truncated_reply_is_failure);
    RUN_TEST(test_200_without_route_is_failure);
    RUN_TEST(test_invalid_callsigns_make_no_request);
    RUN_TEST(test_aircraft_found);
    RUN_TEST(test_aircraft_unknown_and_failed);
    RUN_TEST(test_bad_address_makes_no_request);
    return UNITY_END();
}
