// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_check.cpp
 * @brief route_fits(). See route_check.h.
 */
#include "app/route_check.h"

#include <algorithm>  // std::min, std::max
#include <cmath>      // std::isnan

/**
 * @brief Compares flying via the aircraft with flying direct. See route_check.h.
 *
 * "Detour" is how much longer origin -> aircraft -> destination is than origin -> destination.
 * It is 0 on the direct line and grows as the aircraft gets further from it. It doesn't
 * matter which way round the route is.
 */
bool route_fits(const FlightRoute& route, GeoPoint position) {
    if (!route.has_airports || std::isnan(position.lat_deg) || std::isnan(position.lon_deg)) {
        return true;  // nothing to judge by
    }
    const GeoPoint origin{route.origin_lat_deg, route.origin_lon_deg};
    const GeoPoint destination{route.destination_lat_deg, route.destination_lon_deg};
    const double direct_km = geo::distance_km(origin, destination);
    if (direct_km < route_check_cfg::kMinDirectKm) {
        return false;
    }
    const double detour_km = geo::distance_km(origin, position) + geo::distance_km(position, destination) - direct_km;
    const double allowed_km = std::min(
        std::max(route_check_cfg::kDetourShare * direct_km, route_check_cfg::kMinDetourKm),
        route_check_cfg::kMaxDetourKm);
    return detour_km <= allowed_km;
}
