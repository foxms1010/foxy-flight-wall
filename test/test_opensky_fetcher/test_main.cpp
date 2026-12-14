// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for OpenSkyFetcher: the OAuth flow, the request it builds, token reuse,
 *        the 401 retry and every way a fetch can fail, all against a scripted HTTP client.
 *
 * States responses come from the saved Atlanta fixture
 * (test/fixtures/opensky_states_atl.json, 76 aircraft).
 */
#include <unity.h>

#include <cstdio>   // fopen, fread
#include <cstring>  // strstr

#include "app/flight.h"
#include "app/geo.h"
#include "app/opensky_fetcher.h"
#include "platform/fake/fake_http_client.h"

/** Fixture path, relative to the project folder. */
static const char* const kFixturePath = "test/fixtures/opensky_states_atl.json";

/** Aircraft in the fixture. */
constexpr size_t kFixtureCount = 76;

/** Output capacity for tests. */
constexpr size_t kMaxFlights = 100;

/** A radius big enough to keep every aircraft in the fixture. */
constexpr double kWideRadiusKm = 100.0;

/** Fake credentials. The secret has characters that must be URL-encoded. */
constexpr const char* kClientId = "my-id";
constexpr const char* kClientSecret = "s3cr3t&=";

/** The secret above, URL-encoded: '&' is %26 and '=' is %3D. */
constexpr const char* kEncodedSecret = "s3cr3t%26%3D";

/** Token endpoint responses. expires_in is in seconds. */
constexpr const char* kTokenResponseA = R"({"access_token":"tokenA","expires_in":1800})";
constexpr const char* kTokenResponseB = R"({"access_token":"tokenB","expires_in":1800})";
constexpr const char* kShortTokenResponse = R"({"access_token":"shortlived","expires_in":100})";

/** A valid states response with no aircraft. */
constexpr const char* kEmptyStates = R"({"time":1,"states":null})";

/** Where the demo viewer is: Atlanta airport, the middle of the fixture's area. */
constexpr GeoPoint kAtlanta{33.6407, -84.4277};

static char g_fixture[32 * 1024];  ///< Fixture text, loaded by setUp().
static FakeHttpClient g_http;      ///< Scripted client, recreated by setUp().
static Flight g_flights[kMaxFlights];
static size_t g_count = 0;

/**
 * @brief Runs before every test: loads the fixture and starts with a fresh scripted client.
 */
void setUp() {
    g_http = FakeHttpClient{};
    memset(g_flights, 0, sizeof(g_flights));
    g_count = 12345;  // sentinel: tests check whether fetch() changed it
    memset(g_fixture, 0, sizeof(g_fixture));
    FILE* f = fopen(kFixturePath, "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "fixture not found; are tests running from the project folder?");
    fread(g_fixture, 1, sizeof(g_fixture) - 1, f);
    fclose(f);
}

void tearDown() {}

/**
 * @brief Builds a fetcher for the Atlanta fixture area.
 *
 * @param radius_km  Search radius.
 * @return The config to construct a fetcher with.
 */
static OpenSkyConfig atlanta_config(double radius_km) {
    return OpenSkyConfig{kClientId, kClientSecret, kAtlanta, radius_km};
}

/**
 * @brief The first fetch gets a token, then queries with it.
 *
 * Checks the token request (URL, form body with the secret URL-encoded) and that the states
 * request carries the new token.
 */
void test_first_fetch_gets_token_then_queries() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, kEmptyStates);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());
    TEST_ASSERT_TRUE(g_http.request(0).method == HttpMethod::kPostForm);
    TEST_ASSERT_EQUAL_STRING(opensky_cfg::kTokenUrl, g_http.request(0).url);
    TEST_ASSERT_EQUAL_STRING("", g_http.request(0).bearer);  // asking for a token needs none
    char expected_form[256];
    snprintf(expected_form, sizeof(expected_form), "grant_type=client_credentials&client_id=%s&client_secret=%s",
             kClientId, kEncodedSecret);
    TEST_ASSERT_EQUAL_STRING(expected_form, g_http.request(0).form);

    TEST_ASSERT_TRUE(g_http.request(1).method == HttpMethod::kGet);
    TEST_ASSERT_EQUAL_STRING("tokenA", g_http.request(1).bearer);
}

/**
 * @brief The query covers the right box: at the equator, 111 km is exactly one degree each way.
 *
 * Also catches swapped min/max or lat/lon arguments, which a mirrored test couldn't.
 */
void test_query_url_has_bounding_box() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, kEmptyStates);
    OpenSkyFetcher fetcher(g_http, OpenSkyConfig{kClientId, kClientSecret, GeoPoint{0.0, 0.0}, geo::kKmPerDegreeLat});

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    char expected[256];
    snprintf(expected, sizeof(expected), "%s/api/states/all?lamin=-1.000000&lamax=1.000000&lomin=-1.000000&lomax=1.000000",
             opensky_cfg::kBaseUrl);
    TEST_ASSERT_EQUAL_STRING(expected, g_http.request(1).url);
}

/**
 * @brief The fetch returns the aircraft from the response.
 */
void test_returns_parsed_flights() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, g_fixture);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(kFixtureCount, g_count);
    TEST_ASSERT_EQUAL_STRING("DAL3244", g_flights[0].callsign);
}

/**
 * @brief Aircraft outside the radius (the box's corners, or far away) are dropped.
 */
void test_drops_aircraft_outside_radius() {
    constexpr double kSmallRadiusKm = 3.0;
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, g_fixture);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kSmallRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_TRUE(g_count > 0);
    TEST_ASSERT_TRUE(g_count < kFixtureCount);
    for (size_t i = 0; i < g_count; ++i) {
        const GeoPoint p{g_flights[i].latitude_deg, g_flights[i].longitude_deg};
        TEST_ASSERT_TRUE(geo::distance_km(kAtlanta, p) <= kSmallRadiusKm);
    }
}

/**
 * @brief "No aircraft in the area" is a successful fetch with zero flights.
 */
void test_empty_area_is_success() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, kEmptyStates);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_EQUAL_size_t(0, g_count);
}

/**
 * @brief A second fetch while the token is still valid skips the token request.
 */
void test_reuses_token() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, kEmptyStates);
    g_http.enqueue(200, kEmptyStates);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_TRUE(fetcher.fetch(30000, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());  // one token request, two queries
    TEST_ASSERT_EQUAL_STRING("tokenA", g_http.request(2).bearer);
}

/**
 * @brief The token is renewed kTokenSkewMs before it expires, not at the last moment.
 *
 * With expires_in = 100 s the token is usable for 100000 - 60000 = 40000 ms.
 */
void test_renews_token_before_expiry() {
    const uint32_t usable_ms = 100 * 1000 - opensky_cfg::kTokenSkewMs;
    g_http.enqueue(200, kShortTokenResponse);
    g_http.enqueue(200, kEmptyStates);
    g_http.enqueue(200, kEmptyStates);  // 1 ms before renewal: reuses the token
    g_http.enqueue(200, kTokenResponseB);
    g_http.enqueue(200, kEmptyStates);  // at renewal time: a new token first
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_TRUE(fetcher.fetch(usable_ms - 1, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());

    TEST_ASSERT_TRUE(fetcher.fetch(usable_ms, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_EQUAL_size_t(5, g_http.request_count());
    TEST_ASSERT_EQUAL_STRING(opensky_cfg::kTokenUrl, g_http.request(3).url);
    TEST_ASSERT_EQUAL_STRING("tokenB", g_http.request(4).bearer);
}

/**
 * @brief A 401 means the token was rejected: get a new one and try once more.
 */
void test_retries_once_after_401() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(401, "");
    g_http.enqueue(200, kTokenResponseB);
    g_http.enqueue(200, kEmptyStates);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(4, g_http.request_count());
    TEST_ASSERT_EQUAL_STRING("tokenB", g_http.request(3).bearer);
}

/**
 * @brief Two 401s in a row fail the fetch; it doesn't keep retrying.
 */
void test_gives_up_after_second_401() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(401, "");
    g_http.enqueue(200, kTokenResponseB);
    g_http.enqueue(401, "");
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(4, g_http.request_count());
    TEST_ASSERT_EQUAL_size_t(12345, g_count);  // untouched on failure
}

/**
 * @brief If the token request is refused, no query is sent.
 */
void test_token_refused_fails_without_query() {
    g_http.enqueue(400, R"({"error":"invalid_client"})");
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());
}

/**
 * @brief A token response without an access_token fails the fetch.
 */
void test_token_response_without_token_fails() {
    g_http.enqueue(200, R"({"expires_in":1800})");
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());
}

/**
 * @brief No network at all (no response) fails the fetch.
 */
void test_network_failure_fails() {
    g_http.enqueue_transport_failure();
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
}

/**
 * @brief A server error (503) fails the fetch.
 */
void test_server_error_fails() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(503, "Service Unavailable");
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
}

/**
 * @brief Garbled JSON fails the fetch instead of reporting an empty sky.
 */
void test_malformed_response_fails() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, R"({"time":1,"states":[["abc)");
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
}

/**
 * @brief A response that was cut off by the buffer limit fails the fetch.
 */
void test_truncated_response_fails() {
    g_http.enqueue(200, kTokenResponseA);
    g_http.enqueue(200, g_fixture, /*truncated=*/true);
    OpenSkyFetcher fetcher(g_http, atlanta_config(kWideRadiusKm));

    TEST_ASSERT_FALSE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));
}

/** After set_area() the query covers the new place and radius. */
void test_set_area_moves_the_query() {
    g_http.enqueue(200, R"({"access_token":"tokenA","expires_in":1800})");
    g_http.enqueue(200, R"({"states":null})");
    OpenSkyFetcher fetcher(g_http, atlanta_config(30.0));
    fetcher.set_area(GeoPoint{10.0, 20.0}, 5.0);

    TEST_ASSERT_TRUE(fetcher.fetch(0, g_flights, kMaxFlights, &g_count));

    const GeoBox box = geo::box_around(GeoPoint{10.0, 20.0}, 5.0);
    char expected[opensky_cfg::kUrlSize];
    snprintf(expected, sizeof(expected), opensky_cfg::kStatesUrlFmt, opensky_cfg::kBaseUrl, box.lat_min_deg,
             box.lat_max_deg, box.lon_min_deg, box.lon_max_deg);
    TEST_ASSERT_EQUAL_STRING(expected, g_http.request(1).url);
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_first_fetch_gets_token_then_queries);
    RUN_TEST(test_query_url_has_bounding_box);
    RUN_TEST(test_returns_parsed_flights);
    RUN_TEST(test_drops_aircraft_outside_radius);
    RUN_TEST(test_empty_area_is_success);
    RUN_TEST(test_reuses_token);
    RUN_TEST(test_renews_token_before_expiry);
    RUN_TEST(test_retries_once_after_401);
    RUN_TEST(test_gives_up_after_second_401);
    RUN_TEST(test_token_refused_fails_without_query);
    RUN_TEST(test_token_response_without_token_fails);
    RUN_TEST(test_network_failure_fails);
    RUN_TEST(test_server_error_fails);
    RUN_TEST(test_malformed_response_fails);
    RUN_TEST(test_truncated_response_fails);
    RUN_TEST(test_set_area_moves_the_query);
    return UNITY_END();
}
