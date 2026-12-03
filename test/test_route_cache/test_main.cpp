// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for RouteCache: remembering routes and "unknown", expiry, replacement
 *        when full, and clock wrap-around.
 */
#include <unity.h>

#include <cstdint>  // uint32_t, UINT32_MAX
#include <cstdio>   // snprintf
#include <cstring>  // strncpy, memset

#include "app/flight.h"
#include "app/route_cache.h"

/** Entry lifetime used in these tests, in ms. */
constexpr uint32_t kTtl = 10000;

/** An arbitrary start time, so tests don't accidentally rely on starting at 0. */
constexpr uint32_t kStart = 5000;

/**
 * @brief Builds a known route with a recognisable airline.
 *
 * @param airline  Airline name to store.
 * @return The route.
 */
static FlightRoute make_route(const char* airline) {
    FlightRoute r{};
    r.known = true;
    strncpy(r.airline, airline, sizeof(r.airline) - 1);
    strncpy(r.origin_iata, "BOS", sizeof(r.origin_iata) - 1);
    strncpy(r.destination_iata, "ATL", sizeof(r.destination_iata) - 1);
    return r;
}

static RouteCache g_cache(kTtl);  ///< Cache under test, recreated by setUp().
static FlightRoute g_out;         ///< Output route.

void setUp() {
    g_cache = RouteCache(kTtl);
    memset(&g_out, 0xFF, sizeof(g_out));  // 0xFF so a field left untouched shows up
}

void tearDown() {}

/**
 * @brief An empty cache misses.
 */
void test_empty_cache_misses() {
    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("DAL1132", kStart, &g_out));
}

/**
 * @brief A stored route comes back with its data.
 */
void test_known_route_is_returned() {
    g_cache.put_known("DAL1132", make_route("Delta Air Lines"), kStart);

    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("DAL1132", kStart + 1, &g_out));

    TEST_ASSERT_TRUE(g_out.known);
    TEST_ASSERT_EQUAL_STRING("Delta Air Lines", g_out.airline);
    TEST_ASSERT_EQUAL_STRING("BOS", g_out.origin_iata);
}

/**
 * @brief "Unknown" is remembered too, and the output route is cleared.
 */
void test_unknown_is_remembered() {
    g_cache.put_unknown("N153CJ", kStart);

    TEST_ASSERT_TRUE(CacheResult::kUnknown == g_cache.get("N153CJ", kStart + 1, &g_out));

    TEST_ASSERT_FALSE(g_out.known);
    TEST_ASSERT_EQUAL_STRING("", g_out.airline);
}

/**
 * @brief Other callsigns are not affected by an entry.
 */
void test_callsigns_are_independent() {
    g_cache.put_known("DAL1132", make_route("Delta Air Lines"), kStart);

    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("UAL2294", kStart, &g_out));
}

/**
 * @brief An entry is valid until the TTL is up: 1 ms before is a hit, the TTL itself a miss.
 */
void test_entries_expire() {
    g_cache.put_known("DAL1132", make_route("Delta Air Lines"), kStart);

    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("DAL1132", kStart + kTtl - 1, &g_out));
    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("DAL1132", kStart + kTtl, &g_out));
}

/**
 * @brief Expiry also works for remembered "unknown" answers.
 */
void test_unknown_expires() {
    g_cache.put_unknown("N153CJ", kStart);

    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("N153CJ", kStart + kTtl, &g_out));
}

/**
 * @brief Storing again replaces the earlier answer, whichever kind it was.
 */
void test_put_replaces_existing() {
    g_cache.put_unknown("DAL1132", kStart);
    g_cache.put_known("DAL1132", make_route("Delta Air Lines"), kStart + 100);

    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("DAL1132", kStart + 200, &g_out));

    g_cache.put_unknown("DAL1132", kStart + 300);
    TEST_ASSERT_TRUE(CacheResult::kUnknown == g_cache.get("DAL1132", kStart + 400, &g_out));
}

/**
 * @brief When full, the oldest entry is replaced; the newer ones survive.
 */
void test_full_cache_evicts_oldest() {
    char name[16];
    for (size_t i = 0; i < RouteCache::kCapacity; ++i) {
        snprintf(name, sizeof(name), "CS%u", static_cast<unsigned>(i));
        g_cache.put_known(name, make_route("Airline"), kStart + static_cast<uint32_t>(i));  // CS0 oldest
    }

    g_cache.put_known("NEWEST", make_route("Airline"), kStart + 1000);  // cache is full: evicts CS0

    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("CS0", kStart + 1001, &g_out));
    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("CS1", kStart + 1001, &g_out));
    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("NEWEST", kStart + 1001, &g_out));
}

/**
 * @brief Expiry and eviction order still work when the 32-bit clock wraps past 0.
 */
void test_survives_clock_wrap() {
    const uint32_t near_wrap = UINT32_MAX - 1000;
    g_cache.put_known("DAL1132", make_route("Delta Air Lines"), near_wrap);

    TEST_ASSERT_TRUE(CacheResult::kKnown == g_cache.get("DAL1132", near_wrap + kTtl - 1, &g_out));  // wraps past 0
    TEST_ASSERT_TRUE(CacheResult::kMiss == g_cache.get("DAL1132", near_wrap + kTtl, &g_out));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_empty_cache_misses);
    RUN_TEST(test_known_route_is_returned);
    RUN_TEST(test_unknown_is_remembered);
    RUN_TEST(test_callsigns_are_independent);
    RUN_TEST(test_entries_expire);
    RUN_TEST(test_unknown_expires);
    RUN_TEST(test_put_replaces_existing);
    RUN_TEST(test_full_cache_evicts_oldest);
    RUN_TEST(test_survives_clock_wrap);
    return UNITY_END();
}
