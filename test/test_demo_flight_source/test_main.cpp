// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for DemoFlightSource, which also pin down the FlightSource contract that
 *        every other source (fakes now, live OpenSky later) must follow.
 */
#include <unity.h>

#include <cstring>  // strcmp

#include "app/demo_flight_source.h"
#include "app/flight.h"
#include "app/flight_list.h"  // flight_position
#include "app/flight_source.h"
#include "app/route_check.h"

/** Number of aircraft in the demo response (the Atlanta fixture). */
constexpr size_t kDemoCount = 76;

/** Output capacity with room to spare, so cut-off behavior isn't triggered by accident. */
constexpr size_t kBigCapacity = 100;

static DemoFlightSource g_source;      ///< Source under test.
static Flight g_out[kBigCapacity];     ///< Output array.
static size_t g_count = 0;             ///< Output count.

void setUp() {
    g_source = DemoFlightSource{};  // fresh state for every test
    memset(g_out, 0, sizeof(g_out));
    g_count = 12345;                // sentinel: tests check whether poll() changed it
}

void tearDown() {}

/**
 * @brief Before any request there is nothing to report, and the outputs are left alone.
 */
void test_nothing_before_request() {
    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_source.poll(g_out, kBigCapacity, &g_count));
    TEST_ASSERT_EQUAL_size_t(12345, g_count);
}

/**
 * @brief After a request, the next poll delivers the whole demo list.
 */
void test_request_then_poll_updates() {
    g_source.request_refresh();

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_source.poll(g_out, kBigCapacity, &g_count));
    TEST_ASSERT_EQUAL_size_t(kDemoCount, g_count);
    TEST_ASSERT_EQUAL_STRING("DAL3244", g_out[0].callsign);  // first aircraft in the saved response
}

/**
 * @brief A finished refresh is reported once; the poll after that has nothing new.
 */
void test_result_reported_once() {
    g_source.request_refresh();
    g_source.poll(g_out, kBigCapacity, &g_count);

    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_source.poll(g_out, kBigCapacity, &g_count));
}

/**
 * @brief Each new request produces a new result.
 */
void test_second_request_updates_again() {
    g_source.request_refresh();
    g_source.poll(g_out, kBigCapacity, &g_count);

    g_source.request_refresh();

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_source.poll(g_out, kBigCapacity, &g_count));
}

/**
 * @brief Asking twice before polling still gives one result, not two.
 */
void test_repeated_request_is_one_refresh() {
    g_source.request_refresh();
    g_source.request_refresh();

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_source.poll(g_out, kBigCapacity, &g_count));
    TEST_ASSERT_TRUE(FetchStatus::kNothingNew == g_source.poll(g_out, kBigCapacity, &g_count));
}

/**
 * @brief A list longer than the caller's array is cut to the array's capacity.
 */
void test_cut_to_capacity() {
    constexpr size_t kSmall = 10;
    g_source.request_refresh();

    TEST_ASSERT_TRUE(FetchStatus::kUpdated == g_source.poll(g_out, kSmall, &g_count));
    TEST_ASSERT_EQUAL_size_t(kSmall, g_count);
}

/** The demo flight with this callsign, or nullptr. */
static const Flight* demo_flight(const char* callsign) {
    g_source.request_refresh();
    g_source.poll(g_out, kBigCapacity, &g_count);
    for (size_t i = 0; i < g_count; ++i) {
        if (strcmp(g_out[i].callsign, callsign) == 0) {
            return &g_out[i];
        }
    }
    return nullptr;
}

/**
 * @brief Some demo flights carry an airline, a route that fits where they are, and a type,
 *        so the simulator can show a full card.
 */
void test_sample_route_and_aircraft() {
    const Flight* f = demo_flight("DAL1132");

    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(f->route.known);
    TEST_ASSERT_TRUE(f->route.has_airports);
    TEST_ASSERT_TRUE(f->route.airline[0] != '\0');
    TEST_ASSERT_TRUE(route_fits(f->route, flight_position(*f)));
    TEST_ASSERT_TRUE(f->aircraft.type[0] != '\0');
}

/**
 * @brief One demo flight is private: no airline, a made-up owner, and an answered lookup.
 */
void test_sample_private_aircraft() {
    const Flight* f = demo_flight("EJA23");

    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(f->route.checked);
    TEST_ASSERT_EQUAL_STRING("", f->route.airline);
    TEST_ASSERT_TRUE(f->aircraft.owner[0] != '\0');
}

/**
 * @brief Every sample route fits its aircraft, so none is wasted as "Unknown route".
 */
void test_every_sample_route_fits() {
    demo_flight("DAL1132");  // fills g_out
    for (size_t i = 0; i < g_count; ++i) {
        TEST_ASSERT_TRUE_MESSAGE(route_fits(g_out[i].route, flight_position(g_out[i])), g_out[i].callsign);
    }
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_nothing_before_request);
    RUN_TEST(test_request_then_poll_updates);
    RUN_TEST(test_result_reported_once);
    RUN_TEST(test_second_request_updates_again);
    RUN_TEST(test_repeated_request_is_one_refresh);
    RUN_TEST(test_cut_to_capacity);
    RUN_TEST(test_sample_route_and_aircraft);
    RUN_TEST(test_sample_private_aircraft);
    RUN_TEST(test_every_sample_route_fits);
    return UNITY_END();
}
