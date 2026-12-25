// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_check.cpp
 * @brief route_fits(). See route_check.h.
 */
#include "app/route_check.h"

#include <algorithm>  // std::min, std::max
#include <cmath>      // std::isnan, std::fabs, std::fmod
#include <cstring>    // memcpy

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

namespace {

/**
 * @brief Writes leg number @p leg of a record (stop leg to stop leg+1) into a route.
 *
 * @param record  Remembered route.
 * @param leg     Leg index, below stop_count - 1.
 * @param route   Receives the airports.
 */
void set_leg(const RouteRecord& record, size_t leg, FlightRoute* route) {
    const RouteStop& from = record.stops[leg];
    const RouteStop& to = record.stops[leg + 1];
    memcpy(route->origin_iata, from.iata, sizeof(route->origin_iata));
    memcpy(route->destination_iata, to.iata, sizeof(route->destination_iata));
    route->origin_lat_deg = from.lat_deg;
    route->origin_lon_deg = from.lon_deg;
    route->destination_lat_deg = to.lat_deg;
    route->destination_lon_deg = to.lon_deg;
    route->has_airports = true;
    route->known = true;
}

/**
 * @brief The angle between two compass directions, 0 to 180 degrees.
 *
 * @param a  Direction in degrees, 0 to 360.
 * @param b  Direction in degrees, 0 to 360.
 * @return The smaller angle between them.
 */
double angle_between(double a, double b) {
    const double difference = std::fmod(std::fabs(a - b), 360.0);
    return difference > 180.0 ? 360.0 - difference : difference;
}

}  // namespace

/**
 * @brief Compares the heading with the bearing to the destination. See route_check.h.
 */
bool heading_fits(const FlightRoute& route, GeoPoint position, float heading_deg, float altitude_m) {
    if (!route.has_airports || std::isnan(position.lat_deg) || std::isnan(position.lon_deg) ||
        std::isnan(heading_deg)) {
        return true;  // nothing to judge by
    }
    const GeoPoint origin{route.origin_lat_deg, route.origin_lon_deg};
    const GeoPoint destination{route.destination_lat_deg, route.destination_lon_deg};
    const bool high = altitude_m > route_check_cfg::kMaxManoeuvringAltitudeM;  // false if NaN
    if (!high && (geo::distance_km(origin, position) <= route_check_cfg::kNearAirportKm ||
                  geo::distance_km(position, destination) <= route_check_cfg::kNearAirportKm)) {
        return true;
    }
    return angle_between(geo::bearing_deg(position, destination), heading_deg) <=
           route_check_cfg::kMaxHeadingOffDeg;
}

/**
 * @brief Chooses the leg being flown. See route_check.h.
 */
void apply_route(const RouteRecord& record, GeoPoint position, float heading_deg, FlightRoute* route) {
    if (record.stop_count < 2) {
        return;
    }
    size_t fitting = 0;
    size_t first_fit = 0;
    size_t best = 0;           // the fitting leg flown most nearly straight at its destination
    double best_angle = 360.0;  // more than any real angle
    for (size_t leg = 0; leg + 1 < record.stop_count; ++leg) {
        FlightRoute candidate{};
        set_leg(record, leg, &candidate);
        if (!route_fits(candidate, position)) {
            continue;
        }
        if (fitting++ == 0) {
            first_fit = leg;
        }
        const GeoPoint destination{candidate.destination_lat_deg, candidate.destination_lon_deg};
        const double angle = angle_between(geo::bearing_deg(position, destination), heading_deg);
        if (angle < best_angle) {  // never true if the heading or position is NaN
            best = leg;
            best_angle = angle;
        }
    }
    if (fitting > 1 && best_angle >= 360.0) {
        return;  // several possible legs and nothing to choose by
    }
    set_leg(record, fitting > 1 ? best : first_fit, route);  // no fit: leg 0, which the card rejects
}
