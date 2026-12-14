// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0
// Adapted from TheFlightWall (AxisNimble), modified.

/**
 * @file geo.h
 * @brief Great-circle math on latitude/longitude: distance, bearing and a search box.
 *
 * Ported from TheFlightWall's utils/GeoUtils.h: same formulas, renamed to this project's
 * style, with the magic numbers named and documented. Treats the Earth as a sphere, which is
 * accurate to about 0.5%: plenty for "which plane is closest".
 */
#pragma once

#include <cstddef>  // size_t

/** A point on the Earth's surface, in degrees (WGS-84). */
struct GeoPoint {
    double lat_deg;  ///< Latitude, degrees north (negative = south).
    double lon_deg;  ///< Longitude, degrees east (negative = west).
};

/** A latitude/longitude rectangle, as used by OpenSky's lamin/lamax/lomin/lomax query. */
struct GeoBox {
    double lat_min_deg;  ///< Southern edge.
    double lat_max_deg;  ///< Northern edge.
    double lon_min_deg;  ///< Western edge.
    double lon_max_deg;  ///< Eastern edge.
};

namespace geo {

/** Mean radius of the Earth, in km. */
constexpr double kEarthRadiusKm = 6371.0;

/** Approximate length of one degree of latitude, in km. Used for the quick search box. */
constexpr double kKmPerDegreeLat = 111.0;

/**
 * @brief Distance along the Earth's surface between two points (haversine formula).
 *
 * @param a  First point.
 * @param b  Second point.
 * @return Great-circle distance in km. NaN if either point has a NaN coordinate.
 */
double distance_km(GeoPoint a, GeoPoint b);

/**
 * @brief Compass direction to travel from @p from to reach @p to (initial great-circle bearing).
 *
 * @param from  Starting point.
 * @param to    Destination.
 * @return Bearing in degrees clockwise from true north, in [0, 360).
 */
double bearing_deg(GeoPoint from, GeoPoint to);

/**
 * @brief A rectangle that contains a circle of @p radius_km around @p center.
 *
 * The box is slightly larger than the circle (its corners stick out), so callers that need a
 * true radius should filter the results with distance_km(). Not valid near the poles.
 *
 * @param center     Middle of the box.
 * @param radius_km  Half the box's height and width, in km.
 * @return The bounding box.
 */
GeoBox box_around(GeoPoint center, double radius_km);

/** Number of compass points compass_index() chooses from: N, NE, E, SE, S, SW, W, NW. */
constexpr size_t kCompassPointCount = 8;

/**
 * @brief Which of the eight compass points a direction is closest to.
 *
 * @param deg  Degrees clockwise from north; any finite value (wrapped into 0-360).
 * @return 0 for north, then clockwise: 1 = NE, 2 = E, ... 7 = NW.
 */
size_t compass_index(double deg);

}  // namespace geo
