// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for FlightEnricher: applying remembered routes (instant), and filling the
 *        cache with new lookups (closest first, per-pass budget, "unknown" remembered, failures).
 *
 * Uses a scripted HTTP client and flights placed at known distances from a viewer at (0, 0).
 * The real flow is: apply_cached() before a list is shown, fill_cache() after it, and the new
 * routes appear when apply_cached() runs on the next refresh. These tests follow that flow.
 */
#include <unity.h>

#include <cmath>    // NAN
#include <cstring>  // strncpy, strcmp

#include "app/adsbdb_client.h"
#include "app/flight.h"
#include "app/flight_enricher.h"
#include "app/geo.h"
#include "app/route_cache.h"
#include "platform/fake/fake_http_client.h"

/** The viewer: where the equator meets the prime meridian. */
constexpr GeoPoint kObserver{0.0, 0.0};

/** Cache lifetime: long enough that nothing expires during a test. */
constexpr uint32_t kTtl = 1000000;

/** An arbitrary start time, so tests don't rely on starting at 0. */
constexpr uint32_t kNow = 5000;

/** A found-route answer, as adsbdb would send it. */
constexpr const char* kFoundBody =
    R"({"response":{"flightroute":{"airline":{"name":"Alpha Air"},)"
    R"("origin":{"iata_code":"AAA","municipality":"Alphaville"},)"
    R"("destination":{"iata_code":"BBB","municipality":"Betatown"}}}})";

static FakeHttpClient g_http;
static RouteCache g_cache(kTtl);
static AircraftCache g_aircraft(kTtl);

/** A found-aircraft answer, as adsbdb would send it. */
constexpr const char* kAircraftBody =
    R"({"response":{"aircraft":{"manufacturer":"Cirrus","type":"SR22T",)"
    R"("registered_owner":"Example Aviation LLC"}}})";

/**
 * @brief Builds a flight at a given latitude (longitude 0), so its distance is easy to order.
 *
 * @param callsign   Callsign; may be "" for none.
 * @param lat        Degrees north of the viewer.
 * @param on_ground  Whether it's on the ground.
 * @return The flight, with an empty route.
 */
static Flight make_flight(const char* callsign, double lat, bool on_ground = false) {
    Flight f{};
    strncpy(f.callsign, callsign, sizeof(f.callsign) - 1);
    f.latitude_deg = lat;
    f.longitude_deg = 0.0;
    f.on_ground = on_ground;
    return f;
}

/**
 * @brief True if request number @p i was for the given callsign.
 *
 * @param i         Request index.
 * @param callsign  Callsign expected at the end of the URL.
 * @return Whether the URL ends with it.
 */
static bool request_was_for(size_t i, const char* callsign) {
    const char* url = g_http.request(i).url;
    const size_t url_len = strlen(url);
    const size_t cs_len = strlen(callsign);
    return url_len >= cs_len && strcmp(url + url_len - cs_len, callsign) == 0;
}

void setUp() {
    g_http = FakeHttpClient{};
    g_cache = RouteCache(kTtl);
    g_aircraft = AircraftCache(kTtl);
}

void tearDown() {}

/**
 * @brief Remembered routes are copied into the flights with no network traffic.
 */
void test_apply_cached_copies_routes_without_requests() {
    FlightRoute route{};
    route.known = true;
    strncpy(route.airline, "Cached Air", sizeof(route.airline) - 1);
    g_cache.put_known("NEAR", route, kNow);
    Flight flights[] = {make_flight("NEAR", 1.0)};
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.apply_cached(flights, 1, kNow);

    TEST_ASSERT_TRUE(flights[0].route.known);
    TEST_ASSERT_EQUAL_STRING("Cached Air", flights[0].route.airline);
    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief With a budget of 2 and three unknown flights, the two closest are looked up, in order.
 */
void test_fill_cache_looks_up_closest_first() {
    const Flight flights[] = {make_flight("FAR", 3.0), make_flight("NEAR", 1.0), make_flight("MID", 2.0)};
    g_http.enqueue(200, kFoundBody);
    g_http.enqueue(200, kFoundBody);
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 2, kObserver);

    enricher.fill_cache(flights, 3, kNow);

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());
    TEST_ASSERT_TRUE(request_was_for(0, "NEAR"));
    TEST_ASSERT_TRUE(request_was_for(1, "MID"));
}

/**
 * @brief fill_cache() only remembers answers; routes reach the flights on the next apply_cached().
 */
void test_new_routes_appear_on_next_apply() {
    Flight shown[] = {make_flight("NEAR", 1.0), make_flight("FAR", 3.0)};
    g_http.enqueue(200, kFoundBody);
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 1, kObserver);

    enricher.fill_cache(shown, 2, kNow);

    TEST_ASSERT_FALSE(shown[0].route.known);  // fill_cache doesn't touch the flights it was given

    Flight next_refresh[] = {make_flight("NEAR", 1.0), make_flight("FAR", 3.0)};  // fresh data, no routes
    enricher.apply_cached(next_refresh, 2, kNow + 30000);

    TEST_ASSERT_TRUE(next_refresh[0].route.known);
    TEST_ASSERT_EQUAL_STRING("Alpha Air", next_refresh[0].route.airline);
    TEST_ASSERT_EQUAL_STRING("AAA", next_refresh[0].route.origin_iata);
    TEST_ASSERT_FALSE(next_refresh[1].route.known);  // FAR was over budget
}

/**
 * @brief Over several passes the rest get their turn, and nothing already found is asked twice.
 */
void test_remaining_flights_fill_in_on_later_passes() {
    const Flight flights[] = {make_flight("A", 1.0), make_flight("B", 2.0), make_flight("C", 3.0)};
    g_http.enqueue(200, kFoundBody);
    g_http.enqueue(200, kFoundBody);
    g_http.enqueue(200, kFoundBody);
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 2, kObserver);

    enricher.fill_cache(flights, 3, kNow);
    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());

    enricher.fill_cache(flights, 3, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());  // only C was new
    TEST_ASSERT_TRUE(request_was_for(2, "C"));
}

/**
 * @brief Flights on the ground, without a position, or without a callsign are not looked up.
 */
void test_skips_flights_that_get_no_card() {
    const Flight flights[] = {make_flight("GROUND", 1.0, /*on_ground=*/true), make_flight("NOPOS", NAN),
                              make_flight("", 2.0)};
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.fill_cache(flights, 3, kNow);

    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief "Unknown callsign" is remembered: the next pass doesn't ask again, and the route stays empty.
 */
void test_unknown_callsign_is_not_asked_twice() {
    g_http.enqueue(404, R"({"response":"unknown callsign"})");
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);
    const Flight flights[] = {make_flight("N153CJ", 1.0)};

    enricher.fill_cache(flights, 1, kNow);
    enricher.fill_cache(flights, 1, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());

    Flight next_refresh[] = {make_flight("N153CJ", 1.0)};
    enricher.apply_cached(next_refresh, 1, kNow + 30000);
    TEST_ASSERT_FALSE(next_refresh[0].route.known);
}

/**
 * @brief A failed lookup ends the pass early and is retried next time, not remembered.
 */
void test_failure_stops_pass_and_is_retried() {
    g_http.enqueue(503, "Service Unavailable");
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);
    const Flight flights[] = {make_flight("A", 1.0), make_flight("B", 2.0)};

    enricher.fill_cache(flights, 2, kNow);

    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());  // B was not tried after A failed

    g_http.enqueue(200, kFoundBody);
    g_http.enqueue(200, kFoundBody);
    enricher.fill_cache(flights, 2, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());  // A was asked about again
    TEST_ASSERT_TRUE(request_was_for(1, "A"));
    TEST_ASSERT_TRUE(request_was_for(2, "B"));
}

/**
 * @brief Empty lists are fine for both calls.
 */
void test_empty_list() {
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.apply_cached(nullptr, 0, kNow);
    enricher.fill_cache(nullptr, 0, kNow);

    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief An unknown route still counts as checked, so the card may call the flight private.
 */
void test_apply_marks_answered_routes_checked() {
    g_cache.put_unknown("NEAR", kNow);
    Flight flights[] = {make_flight("NEAR", 1.0), make_flight("NEW", 2.0)};
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.apply_cached(flights, 2, kNow);

    TEST_ASSERT_TRUE(flights[0].route.checked);
    TEST_ASSERT_FALSE(flights[1].route.checked);
}

/**
 * @brief After the routes, aircraft are looked up too and reach the flights on the next apply.
 */
void test_aircraft_are_looked_up_after_routes() {
    Flight flight = make_flight("NEAR", 1.0);
    strncpy(flight.icao24, "adecb6", sizeof(flight.icao24) - 1);
    g_http.enqueue(200, kFoundBody);
    g_http.enqueue(200, kAircraftBody);
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.fill_cache(&flight, 1, kNow);
    enricher.fill_cache(&flight, 1, kNow + 30000);  // both remembered: no new requests
    enricher.apply_cached(&flight, 1, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());
    TEST_ASSERT_TRUE(request_was_for(1, "adecb6"));
    TEST_ASSERT_EQUAL_STRING("Cirrus SR22T", flight.aircraft.type);
    TEST_ASSERT_EQUAL_STRING("Example Aviation LLC", flight.aircraft.owner);
}

/**
 * @brief An aircraft with no callsign still gets its type and owner.
 */
void test_aircraft_without_callsign_is_looked_up() {
    Flight flight = make_flight("", 1.0);
    strncpy(flight.icao24, "adecb6", sizeof(flight.icao24) - 1);
    g_http.enqueue(200, kAircraftBody);
    AdsbdbClient client(g_http);
    FlightEnricher enricher(client, g_cache, g_aircraft, 3, kObserver);

    enricher.fill_cache(&flight, 1, kNow);
    enricher.apply_cached(&flight, 1, kNow);

    TEST_ASSERT_EQUAL_STRING("Cirrus SR22T", flight.aircraft.type);
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_apply_cached_copies_routes_without_requests);
    RUN_TEST(test_fill_cache_looks_up_closest_first);
    RUN_TEST(test_new_routes_appear_on_next_apply);
    RUN_TEST(test_remaining_flights_fill_in_on_later_passes);
    RUN_TEST(test_skips_flights_that_get_no_card);
    RUN_TEST(test_unknown_callsign_is_not_asked_twice);
    RUN_TEST(test_failure_stops_pass_and_is_retried);
    RUN_TEST(test_empty_list);
    RUN_TEST(test_apply_marks_answered_routes_checked);
    RUN_TEST(test_aircraft_are_looked_up_after_routes);
    RUN_TEST(test_aircraft_without_callsign_is_looked_up);
    return UNITY_END();
}
