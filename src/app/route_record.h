// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_record.h
 * @brief What is remembered from route and airline lookups.
 *
 * A route file lists every stop a callsign makes, so which leg is being flown is only decided
 * when the route is shown (see apply_route() in route_check.h). An out-and-back callsign then
 * stays right for the whole time its route is remembered.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint8_t

#include "app/flight.h"

/** Sizes of the remembered route. */
namespace route_cfg {

/** Most stops kept for one callsign (3 legs). Longer routes are treated as unknown. */
constexpr size_t kMaxStops = 4;

/** An ICAO airline code, e.g. "DAL", including the terminating '\0'. */
constexpr size_t kAirlineCodeSize = 3 + 1;

}  // namespace route_cfg

/** One airport on a route. */
struct RouteStop {
    char iata[flight_limits::kIataSize];  ///< Airport code; "" if the airport has none.
    float lat_deg;                        ///< Airport latitude.
    float lon_deg;                        ///< Airport longitude.
};

/** The stops a callsign makes, in order. */
struct RouteRecord {
    uint8_t stop_count;                    ///< Stops in use: 0 (no usable route) or 2 and up.
    RouteStop stops[route_cfg::kMaxStops];  ///< The airports.
};

/** An airline, looked up by the first three letters of a callsign. */
struct AirlineInfo {
    char name[flight_limits::kAirlineSize];  ///< Airline name; longer names are cut short.
};
