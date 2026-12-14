// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for VrsClient: which callsigns it asks about, the request it builds, and
 *        how it reads every kind of answer, against a scripted HTTP client.
 */
#include <unity.h>

#include "app/route_record.h"
#include "app/vrs_client.h"
#include "platform/fake/fake_http_client.h"

/** A found route file, cut down to the fields used. */
constexpr const char* kBody = R"({"_airports":[{"iata":"ATL","lat":33.6,"lon":-84.4},)"
                              R"({"iata":"BUF","lat":42.9,"lon":-78.7}]})";

static FakeHttpClient g_http;
static RouteRecord g_record;

void setUp() {
    g_http = FakeHttpClient{};
    g_record = RouteRecord{};
}

void tearDown() {}

/**
 * @brief The file is found in the folder named by the callsign's first two letters.
 */
void test_found() {
    g_http.enqueue(200, kBody);
    VrsClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFound == client.lookup("DAL2334", &g_record));

    TEST_ASSERT_EQUAL_STRING("BUF", g_record.stops[1].iata);
    TEST_ASSERT_TRUE(g_http.request(0).method == HttpMethod::kGet);
    TEST_ASSERT_EQUAL_STRING("https://vrs-standing-data.adsb.lol/routes/DA/DAL2334.json", g_http.request(0).url);
    TEST_ASSERT_EQUAL_STRING("", g_http.request(0).bearer);  // no key
}

/**
 * @brief No file for the callsign is a definite answer.
 */
void test_404_is_unknown() {
    g_http.enqueue(404, "Not Found");
    VrsClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("DAL2334", &g_record));
    TEST_ASSERT_EQUAL_UINT8(0, g_record.stop_count);
}

/**
 * @brief Server errors, no network and garbled replies are all worth retrying.
 */
void test_failures() {
    g_http.enqueue(503, "Service Unavailable");
    g_http.enqueue_transport_failure();
    g_http.enqueue(200, "<html>");
    VrsClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL2334", &g_record));
    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL2334", &g_record));
    TEST_ASSERT_TRUE(LookupResult::kFailed == client.lookup("DAL2334", &g_record));
}

/**
 * @brief A file too big for the buffer would be too big every time, so it is remembered as
 *        unknown rather than retried (a retry would block every other lookup).
 */
void test_oversized_file_is_unknown() {
    g_http.enqueue(200, kBody, /*truncated=*/true);
    g_http.enqueue(200, R"({"_airports":[]})");
    VrsClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("DAL2334", &g_record));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("DAL2334", &g_record));  // no usable stops
}

/**
 * @brief Only airline callsigns (3 letters, then a number) have route files.
 */
void test_airline_callsigns() {
    TEST_ASSERT_TRUE(is_airline_callsign("DAL2334"));
    TEST_ASSERT_TRUE(is_airline_callsign("BAW12AB"));
    TEST_ASSERT_FALSE(is_airline_callsign("N153CJ"));
    TEST_ASSERT_FALSE(is_airline_callsign("DAL"));
    TEST_ASSERT_FALSE(is_airline_callsign("dal2334"));
    TEST_ASSERT_FALSE(is_airline_callsign("DAL1/.."));
    TEST_ASSERT_FALSE(is_airline_callsign("DAL123456"));
    TEST_ASSERT_FALSE(is_airline_callsign(""));
    TEST_ASSERT_FALSE(is_airline_callsign(nullptr));
}

/**
 * @brief Other callsigns are answered "unknown" without a request.
 */
void test_other_callsigns_make_no_request() {
    VrsClient client(g_http);

    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup("N153CJ", &g_record));
    TEST_ASSERT_TRUE(LookupResult::kUnknown == client.lookup(nullptr, &g_record));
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
    RUN_TEST(test_failures);
    RUN_TEST(test_oversized_file_is_unknown);
    RUN_TEST(test_airline_callsigns);
    RUN_TEST(test_other_callsigns_make_no_request);
    return UNITY_END();
}
