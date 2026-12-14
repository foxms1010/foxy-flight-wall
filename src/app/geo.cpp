// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0
// Adapted from TheFlightWall (AxisNimble), modified.

/**
 * @file geo.cpp
 * @brief Spherical-Earth distance, bearing and bounding box. Formulas from TheFlightWall's
 *        utils/GeoUtils.h.
 */
#include "app/geo.h"

#include <cmath>  // sin, cos, asin, atan2, sqrt, fmod

namespace {

/** Pi, spelled out because M_PI isn't standard C++. */
constexpr double kPi = 3.14159265358979323846;

/** Degrees in a full circle. */
constexpr double kFullCircleDeg = 360.0;

/**
 * @brief Converts degrees to radians, which the C math functions expect.
 *
 * @param deg  Angle in degrees.
 * @return The same angle in radians.
 */
double to_rad(double deg) {
    return deg * kPi / 180.0;
}

/**
 * @brief Converts radians back to degrees.
 *
 * @param rad  Angle in radians.
 * @return The same angle in degrees.
 */
double to_deg(double rad) {
    return rad * 180.0 / kPi;
}

}  // namespace

namespace geo {

/**
 * @brief Haversine distance. See geo.h.
 *
 * The haversine form stays accurate for short distances, where the simpler cosine formula
 * loses precision. NaN inputs propagate through the math to a NaN result.
 */
double distance_km(GeoPoint a, GeoPoint b) {
    const double dlat = to_rad(b.lat_deg - a.lat_deg);
    const double dlon = to_rad(b.lon_deg - a.lon_deg);
    // h is the haversine of the central angle between the points.
    const double h = std::sin(dlat / 2) * std::sin(dlat / 2) +
                     std::cos(to_rad(a.lat_deg)) * std::cos(to_rad(b.lat_deg)) *
                         std::sin(dlon / 2) * std::sin(dlon / 2);
    const double central_angle = 2 * std::asin(std::sqrt(h));
    return kEarthRadiusKm * central_angle;
}

/**
 * @brief Initial great-circle bearing. See geo.h.
 */
double bearing_deg(GeoPoint from, GeoPoint to) {
    const double dlon = to_rad(to.lon_deg - from.lon_deg);
    const double lat1 = to_rad(from.lat_deg);
    const double lat2 = to_rad(to.lat_deg);
    const double east = std::sin(dlon) * std::cos(lat2);
    const double north = std::cos(lat1) * std::sin(lat2) - std::sin(lat1) * std::cos(lat2) * std::cos(dlon);
    // atan2 gives -180..180 with 0 = north; shift into 0..360.
    return std::fmod(to_deg(std::atan2(east, north)) + kFullCircleDeg, kFullCircleDeg);
}

/**
 * @brief Nearest of the eight compass points. See geo.h.
 */
size_t compass_index(double deg) {
    const double step = kFullCircleDeg / kCompassPointCount;  // 45 degrees per point
    double wrapped = std::fmod(deg, kFullCircleDeg);
    if (wrapped < 0) {
        wrapped += kFullCircleDeg;  // fmod keeps the sign of a negative angle
    }
    // Shift by half a step so each point owns the 45 degrees centred on it.
    return static_cast<size_t>((wrapped + step / 2) / step) % kCompassPointCount;
}

/**
 * @brief Bounding box around a circle. See geo.h.
 *
 * Degrees of longitude get shorter toward the poles (by cos(latitude)), so the box needs more
 * degrees of longitude than latitude to cover the same distance.
 */
GeoBox box_around(GeoPoint center, double radius_km) {
    const double lat_delta = radius_km / kKmPerDegreeLat;
    const double lon_delta = radius_km / (kKmPerDegreeLat * std::cos(to_rad(center.lat_deg)));
    return GeoBox{
        center.lat_deg - lat_delta,
        center.lat_deg + lat_delta,
        center.lon_deg - lon_delta,
        center.lon_deg + lon_delta,
    };
}

}  // namespace geo
