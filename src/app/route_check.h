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

#include <cmath>  // NAN

#include "app/flight.h"
#include "app/geo.h"
#include "app/route_record.h"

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

/** Within this distance of either airport, in km, a low plane's heading isn't judged: it may be
 *  turning every way to depart or arrive. */
constexpr double kNearAirportKm = 150.0;

/** Largest believable angle, in degrees, between the heading and the way to the destination. */
constexpr double kMaxHeadingOffDeg = 90.0;

/** Above this altitude, in metres (20,000 ft), a plane is passing over an airport rather than
 *  departing or arriving, so its heading is judged however close it is. */
constexpr double kMaxManoeuvringAltitudeM = 6096.0;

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

/**
 * @brief Whether an aircraft's heading agrees with where @p route is going.
 *
 * Catches wrong routes that pass route_fits(), which long routes often do.
 *
 * @param route        Route with airport positions.
 * @param position     Where the aircraft is.
 * @param heading_deg  Which way it is flying, or NaN.
 * @param altitude_m   Its barometric altitude, or NaN (treated as low).
 * @return False only if the aircraft is flying away from the destination, and is either far
 *         from both airports or too high to be departing or arriving. Anything that can't be
 *         checked returns true.
 */
bool heading_fits(const FlightRoute& route, GeoPoint position, float heading_deg, float altitude_m = NAN);

/**
 * @brief Fills a flight's origin and destination with the leg of @p record it is flying.
 *
 * The leg that fits the position (route_fits()) is chosen. If several do, as on an
 * out-and-back route, it is the one whose destination is nearest the heading; with no heading
 * the route is left empty rather than guessed. If none fits, the first leg is filled in, and
 * route_fits() then rejects it.
 *
 * @param record       Remembered route. Nothing is changed if it has fewer than 2 stops.
 * @param position     Where the aircraft is.
 * @param heading_deg  Which way it is flying, or NaN.
 * @param route        Receives the leg. Its airline and checked fields are not touched.
 */
void apply_route(const RouteRecord& record, GeoPoint position, float heading_deg, FlightRoute* route);
