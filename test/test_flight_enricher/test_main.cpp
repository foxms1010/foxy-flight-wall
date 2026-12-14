// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for FlightEnricher: applying remembered answers (instant), and filling the
 *        caches with new lookups (routes, then airlines, then aircraft; closest first, per-pass
 *        budget, "unknown" remembered, failures).
 *
 * Uses a scripted HTTP client and flights placed at known distances from a viewer at (0, 0).
 * The real flow is: apply_cached() before a list is shown, fill_cache() after it, and the new
 * details appear when apply_cached() runs on the next refresh. These tests follow that flow.
 */
#include <unity.h>

#include <cmath>    // NAN
#include <cstring>  // strncpy, strcmp, strstr

#include "app/adsbdb_client.h"
#include "app/flight.h"
#include "app/flight_enricher.h"
#include "app/geo.h"
#include "app/route_record.h"
#include "app/vrs_client.h"
#include "platform/fake/fake_http_client.h"

/** The viewer: where the equator meets the prime meridian. */
constexpr GeoPoint kObserver{0.0, 0.0};

/** Cache lifetime: long enough that nothing expires during a test. */
constexpr uint32_t kTtl = 1000000;

/** An arbitrary start time, so tests don't rely on starting at 0. */
constexpr uint32_t kNow = 5000;

/** A route file running north from the viewer, so flights placed there fit it. */
constexpr const char* kRouteBody =
    R"({"_airports":[{"iata":"AAA","lat":0,"lon":0},{"iata":"BBB","lat":10,"lon":0}]})";

/** An airline answer. */
constexpr const char* kAirlineBody = R"({"response":[{"name":"Alpha Air"}]})";

/** An aircraft answer. */
constexpr const char* kAircraftBody =
    R"({"response":{"aircraft":{"manufacturer":"Cirrus","type":"SR22T",)"
    R"("registered_owner":"Example Aviation LLC"}}})";

static FakeHttpClient g_http;
static VrsClient g_vrs(g_http);
static AdsbdbClient g_adsbdb(g_http);
static RouteCache g_routes(kTtl);
static AirlineCache g_airlines(kTtl);
static AircraftCache g_aircraft(kTtl);

/**
 * @brief Builds an enricher over the shared fakes and caches.
 *
 * @param budget  Most lookups of each kind per pass.
 * @return The enricher.
 */
static FlightEnricher enricher_with(size_t budget) {
    return FlightEnricher(g_vrs, g_adsbdb, g_routes, g_airlines, g_aircraft, budget, kObserver);
}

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
    f.heading_deg = 0.0f;
    f.on_ground = on_ground;
    return f;
}

/**
 * @brief Whether request number @p i had @p part in its URL.
 *
 * @param i     Request index.
 * @param part  Text expected in the URL.
 * @return True if it is there.
 */
static bool request_has(size_t i, const char* part) { return strstr(g_http.request(i).url, part) != nullptr; }

void setUp() {
    g_http = FakeHttpClient{};
    g_routes = RouteCache(kTtl);
    g_airlines = AirlineCache(kTtl);
    g_aircraft = AircraftCache(kTtl);
}

void tearDown() {}

/**
 * @brief Remembered routes and airlines are copied into the flights with no network traffic.
 */
void test_apply_cached_copies_without_requests() {
    RouteRecord record{};
    record.stop_count = 2;
    strncpy(record.stops[0].iata, "AAA", 3);
    strncpy(record.stops[1].iata, "BBB", 3);
    record.stops[1].lat_deg = 10.0f;
    g_routes.put_known("ABC1", record, kNow);
    AirlineInfo airline{};
    strncpy(airline.name, "Cached Air", sizeof(airline.name) - 1);
    g_airlines.put_known("ABC", airline, kNow);
    Flight flight = make_flight("ABC1", 1.0);

    enricher_with(3).apply_cached(&flight, 1, kNow);

    TEST_ASSERT_TRUE(flight.route.known);
    TEST_ASSERT_TRUE(flight.route.checked);
    TEST_ASSERT_EQUAL_STRING("AAA", flight.route.origin_iata);
    TEST_ASSERT_EQUAL_STRING("BBB", flight.route.destination_iata);
    TEST_ASSERT_EQUAL_STRING("Cached Air", flight.route.airline);
    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief Routes come first, closest flight first; then the airline, asked once however many
 *        of its flights there are.
 */
void test_routes_closest_first_then_one_airline() {
    const Flight flights[] = {make_flight("ABC3", 3.0), make_flight("ABC1", 1.0), make_flight("ABC2", 2.0)};
    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(200, kAirlineBody);

    enricher_with(2).fill_cache(flights, 3, kNow);

    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());
    TEST_ASSERT_TRUE(request_has(0, "/AB/ABC1.json"));
    TEST_ASSERT_TRUE(request_has(1, "/AB/ABC2.json"));
    TEST_ASSERT_TRUE(request_has(2, "/v0/airline/ABC"));
}

/**
 * @brief fill_cache() only remembers answers; they reach the flights on the next apply_cached().
 */
void test_new_details_appear_on_next_apply() {
    Flight shown = make_flight("ABC1", 1.0);
    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(200, kAirlineBody);
    FlightEnricher enricher = enricher_with(3);

    enricher.fill_cache(&shown, 1, kNow);
    TEST_ASSERT_FALSE(shown.route.known);  // fill_cache doesn't touch the flights it was given

    Flight next = make_flight("ABC1", 1.0);  // fresh data, no route
    enricher.apply_cached(&next, 1, kNow + 30000);

    TEST_ASSERT_EQUAL_STRING("BBB", next.route.destination_iata);
    TEST_ASSERT_EQUAL_STRING("Alpha Air", next.route.airline);
}

/**
 * @brief Over several passes the rest get their turn, and nothing already found is asked twice.
 */
void test_remaining_flights_fill_in_on_later_passes() {
    const Flight flights[] = {make_flight("ABC1", 1.0), make_flight("ABC2", 2.0)};
    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(200, kAirlineBody);
    g_http.enqueue(200, kRouteBody);
    FlightEnricher enricher = enricher_with(1);

    enricher.fill_cache(flights, 2, kNow);
    enricher.fill_cache(flights, 2, kNow + 30000);
    enricher.fill_cache(flights, 2, kNow + 60000);

    TEST_ASSERT_EQUAL_size_t(3, g_http.request_count());
    TEST_ASSERT_TRUE(request_has(2, "ABC2.json"));
}

/**
 * @brief Flights on the ground, without a position, or without a callsign are not looked up.
 */
void test_skips_flights_that_get_no_card() {
    const Flight flights[] = {make_flight("ABC1", 1.0, /*on_ground=*/true), make_flight("ABC2", NAN),
                              make_flight("", 2.0)};

    enricher_with(3).fill_cache(flights, 3, kNow);

    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief A private callsign has no route or airline to ask about, and that is certain at once.
 */
void test_private_callsign_is_settled_without_requests() {
    Flight flight = make_flight("N153CJ", 1.0);
    FlightEnricher enricher = enricher_with(3);

    enricher.fill_cache(&flight, 1, kNow);
    enricher.apply_cached(&flight, 1, kNow);

    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
    TEST_ASSERT_TRUE(flight.route.checked);
    TEST_ASSERT_FALSE(flight.route.known);
}

/**
 * @brief An unlisted route or airline is remembered and not asked about again.
 */
void test_unknown_is_not_asked_twice() {
    g_http.enqueue(404, "Not Found");
    g_http.enqueue(404, R"({"response":"unknown airline"})");
    Flight flight = make_flight("ABC1", 1.0);
    FlightEnricher enricher = enricher_with(3);

    enricher.fill_cache(&flight, 1, kNow);
    enricher.fill_cache(&flight, 1, kNow + 30000);
    enricher.apply_cached(&flight, 1, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());
    TEST_ASSERT_TRUE(flight.route.checked);
    TEST_ASSERT_FALSE(flight.route.known);
}

/**
 * @brief Until the airline lookup has answered, it isn't certain there is no airline.
 */
void test_unanswered_airline_is_not_checked() {
    Flight flight = make_flight("ABC1", 1.0);

    enricher_with(3).apply_cached(&flight, 1, kNow);

    TEST_ASSERT_FALSE(flight.route.checked);
}

/**
 * @brief A failed route lookup ends the route pass, but the other service is still asked.
 */
void test_route_failure_does_not_stop_adsbdb() {
    g_http.enqueue(503, "Service Unavailable");
    g_http.enqueue(200, kAirlineBody);
    const Flight flights[] = {make_flight("ABC1", 1.0), make_flight("ABC2", 2.0)};
    FlightEnricher enricher = enricher_with(3);

    enricher.fill_cache(flights, 2, kNow);

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());  // ABC2's route was not tried
    TEST_ASSERT_TRUE(request_has(1, "/v0/airline/ABC"));

    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(200, kRouteBody);
    enricher.fill_cache(flights, 2, kNow + 30000);

    TEST_ASSERT_TRUE(request_has(2, "ABC1.json"));  // retried
}

/**
 * @brief An adsbdb failure ends that pass: aircraft aren't asked about either.
 */
void test_adsbdb_failure_stops_adsbdb_lookups() {
    Flight flight = make_flight("ABC1", 1.0);
    strncpy(flight.icao24, "adecb6", sizeof(flight.icao24) - 1);
    g_http.enqueue(200, kRouteBody);
    g_http.enqueue(503, "Service Unavailable");

    enricher_with(3).fill_cache(&flight, 1, kNow);

    TEST_ASSERT_EQUAL_size_t(2, g_http.request_count());
}

/**
 * @brief Empty lists are fine for both calls.
 */
void test_empty_list() {
    FlightEnricher enricher = enricher_with(3);

    enricher.apply_cached(nullptr, 0, kNow);
    enricher.fill_cache(nullptr, 0, kNow);

    TEST_ASSERT_EQUAL_size_t(0, g_http.request_count());
}

/**
 * @brief Aircraft are looked up last, and work for flights with no callsign.
 */
void test_aircraft_are_looked_up() {
    Flight flight = make_flight("", 1.0);
    strncpy(flight.icao24, "adecb6", sizeof(flight.icao24) - 1);
    g_http.enqueue(200, kAircraftBody);
    FlightEnricher enricher = enricher_with(3);

    enricher.fill_cache(&flight, 1, kNow);
    enricher.fill_cache(&flight, 1, kNow + 30000);  // remembered: no new request
    enricher.apply_cached(&flight, 1, kNow + 30000);

    TEST_ASSERT_EQUAL_size_t(1, g_http.request_count());
    TEST_ASSERT_EQUAL_STRING("Cirrus SR22T", flight.aircraft.type);
    TEST_ASSERT_EQUAL_STRING("Example Aviation LLC", flight.aircraft.owner);
}

/** After set_observer() "closest" is measured from the new place. */
void test_set_observer_changes_closest() {
    const Flight flights[] = {make_flight("ABC1", 1.0), make_flight("ABC9", 9.0)};
    g_http.enqueue(200, kRouteBody);
    FlightEnricher enricher = enricher_with(1);
    enricher.set_observer(GeoPoint{9.0, 0.0});

    enricher.fill_cache(flights, 2, kNow);

    TEST_ASSERT_TRUE(request_has(0, "ABC9.json"));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_apply_cached_copies_without_requests);
    RUN_TEST(test_routes_closest_first_then_one_airline);
    RUN_TEST(test_new_details_appear_on_next_apply);
    RUN_TEST(test_remaining_flights_fill_in_on_later_passes);
    RUN_TEST(test_skips_flights_that_get_no_card);
    RUN_TEST(test_private_callsign_is_settled_without_requests);
    RUN_TEST(test_unknown_is_not_asked_twice);
    RUN_TEST(test_unanswered_airline_is_not_checked);
    RUN_TEST(test_route_failure_does_not_stop_adsbdb);
    RUN_TEST(test_adsbdb_failure_stops_adsbdb_lookups);
    RUN_TEST(test_empty_list);
    RUN_TEST(test_aircraft_are_looked_up);
    RUN_TEST(test_set_observer_changes_closest);
    return UNITY_END();
}
