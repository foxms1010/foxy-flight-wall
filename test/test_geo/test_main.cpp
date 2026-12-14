// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for geo.h: distance, bearing and bounding box.
 *
 * Uses points on the equator and the prime meridian, where the right answers follow from
 * simple geometry (fractions of the Earth's circumference), not from the code under test.
 */
#include <unity.h>

#include <cmath>  // NAN, std::isnan

#include "app/geo.h"

/** Pi, spelled out because M_PI isn't standard C++. */
constexpr double kPi = 3.14159265358979323846;

/** Allowed error for distances, in km. */
constexpr float kKmTolerance = 0.1f;

/** Allowed error for angles and box edges, in degrees. */
constexpr float kDegTolerance = 0.001f;

/** Where the equator meets the prime meridian. */
constexpr GeoPoint kOrigin{0.0, 0.0};

/** One km per degree of arc: the Earth's circumference divided by 360. */
static const double kKmPerDegreeArc = geo::kEarthRadiusKm * kPi / 180.0;

void setUp() {}
void tearDown() {}

/**
 * @brief A point is 0 km from itself.
 */
void test_distance_to_self_is_zero() {
    TEST_ASSERT_FLOAT_WITHIN(kKmTolerance, 0.0f, static_cast<float>(geo::distance_km(kOrigin, kOrigin)));
}

/**
 * @brief One degree north along a meridian is 1/360 of the circumference.
 */
void test_distance_one_degree_north() {
    const double km = geo::distance_km(kOrigin, GeoPoint{1.0, 0.0});
    TEST_ASSERT_FLOAT_WITHIN(kKmTolerance, static_cast<float>(kKmPerDegreeArc), static_cast<float>(km));
}

/**
 * @brief A quarter of the way around the equator is a quarter of the circumference.
 */
void test_distance_quarter_equator() {
    const double km = geo::distance_km(kOrigin, GeoPoint{0.0, 90.0});
    TEST_ASSERT_FLOAT_WITHIN(kKmTolerance, static_cast<float>(90.0 * kKmPerDegreeArc), static_cast<float>(km));
}

/**
 * @brief A missing coordinate gives NaN, so callers can tell "unknown" from "close".
 */
void test_distance_with_nan_is_nan() {
    TEST_ASSERT_TRUE(std::isnan(geo::distance_km(kOrigin, GeoPoint{NAN, 0.0})));
}

/**
 * @brief The four compass points from the origin: N = 0, E = 90, S = 180, W = 270.
 */
void test_bearing_compass_points() {
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 0.0f, static_cast<float>(geo::bearing_deg(kOrigin, GeoPoint{1.0, 0.0})));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 90.0f, static_cast<float>(geo::bearing_deg(kOrigin, GeoPoint{0.0, 1.0})));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 180.0f, static_cast<float>(geo::bearing_deg(kOrigin, GeoPoint{-1.0, 0.0})));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 270.0f, static_cast<float>(geo::bearing_deg(kOrigin, GeoPoint{0.0, -1.0})));
}

/**
 * @brief At the equator, a box of kKmPerDegreeLat km reaches one degree each way.
 */
void test_box_around_equator() {
    const GeoBox box = geo::box_around(kOrigin, geo::kKmPerDegreeLat);

    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, -1.0f, static_cast<float>(box.lat_min_deg));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 1.0f, static_cast<float>(box.lat_max_deg));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, -1.0f, static_cast<float>(box.lon_min_deg));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 1.0f, static_cast<float>(box.lon_max_deg));
}

/**
 * @brief Away from the equator, degrees of longitude are shorter, so the box is wider in degrees.
 */
void test_box_wider_in_longitude_at_60_north() {
    const GeoBox box = geo::box_around(GeoPoint{60.0, 0.0}, geo::kKmPerDegreeLat);

    // cos(60°) = 0.5, so one degree of longitude is half as long and the box spans 2 degrees each way.
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, -2.0f, static_cast<float>(box.lon_min_deg));
    TEST_ASSERT_FLOAT_WITHIN(kDegTolerance, 2.0f, static_cast<float>(box.lon_max_deg));
}

/**
 * @brief Each of the eight points covers 45 degrees centred on its direction: 0 = N, 2 = E.
 */
void test_compass_index() {
    TEST_ASSERT_EQUAL_size_t(0, geo::compass_index(0.0));
    TEST_ASSERT_EQUAL_size_t(0, geo::compass_index(22.4));
    TEST_ASSERT_EQUAL_size_t(1, geo::compass_index(22.6));
    TEST_ASSERT_EQUAL_size_t(2, geo::compass_index(90.0));
    TEST_ASSERT_EQUAL_size_t(4, geo::compass_index(180.0));
    TEST_ASSERT_EQUAL_size_t(7, geo::compass_index(315.0));
    TEST_ASSERT_EQUAL_size_t(0, geo::compass_index(350.0));  // wraps back to north
}

/**
 * @brief Angles outside 0-360 still land on the right point.
 */
void test_compass_index_out_of_range() {
    TEST_ASSERT_EQUAL_size_t(6, geo::compass_index(-90.0));
    TEST_ASSERT_EQUAL_size_t(2, geo::compass_index(450.0));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_distance_to_self_is_zero);
    RUN_TEST(test_distance_one_degree_north);
    RUN_TEST(test_distance_quarter_equator);
    RUN_TEST(test_distance_with_nan_is_nan);
    RUN_TEST(test_bearing_compass_points);
    RUN_TEST(test_box_around_equator);
    RUN_TEST(test_box_wider_in_longitude_at_60_north);
    RUN_TEST(test_compass_index);
    RUN_TEST(test_compass_index_out_of_range);
    return UNITY_END();
}
