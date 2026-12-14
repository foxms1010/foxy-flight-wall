// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_check.h
 * @brief Catches routes that can't be right, by comparing them with where the aircraft is.
 *
 * Route databases are keyed by callsign, and airlines reuse flight numbers for other city
 * pairs, so a stored route is often out of date. A route is rejected when flying via the
 * aircraft's position would be much longer than flying directly. Passing the check doesn't
 * prove a route is right; failing it shows it is very likely wrong.
 */
#pragma once

#include "app/flight.h"
#include "app/geo.h"

/** How far off the direct line an aircraft may be and still believe its route. */
namespace route_check_cfg {

/** Allowed extra distance, as a share of the direct distance between the airports. */
constexpr double kDetourShare = 0.15;

/** Smallest allowance, in km: departures, arrivals and holding patterns on short flights. */
constexpr double kMinDetourKm = 150.0;

/** Largest allowance, in km, so long flights aren't believed from far off their path. */
constexpr double kMaxDetourKm = 500.0;

/** Airports closer than this, in km, aren't a route an airline flight would take. */
constexpr double kMinDirectKm = 50.0;

}  // namespace route_check_cfg

/**
 * @brief Whether an aircraft at @p position could be flying @p route.
 *
 * @param route     Route with airport positions.
 * @param position  Where the aircraft is.
 * @return False only if the route can be checked and doesn't fit. A route without airport
 *         positions, or an unknown aircraft position, can't be checked and returns true.
 */
bool route_fits(const FlightRoute& route, GeoPoint position);
