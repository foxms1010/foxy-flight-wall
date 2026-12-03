// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_list.h
 * @brief Turns a raw list of aircraft into the list the display shows.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"
#include "app/geo.h"

/**
 * @brief Whether an aircraft belongs on the display: in the air, with a known position.
 *
 * The single definition of "shown on a card", shared by select_airborne_by_distance() and by
 * anything that wants to report how many aircraft will be shown.
 *
 * @param flight  Aircraft to check.
 * @return True if it is not on the ground and both latitude and longitude are known.
 */
bool is_shown(const Flight& flight);

/**
 * @brief Keeps only aircraft in the air with a known position, sorted closest-first.
 *
 * Works in place: the kept flights are moved to the front of @p flights, in order of distance
 * from @p observer. Entries after the returned count are left in an unspecified state. Aircraft
 * on the ground are dropped (at an airport they would always be "closest"), as are aircraft
 * whose latitude or longitude is unknown.
 *
 * @param flights   Array to filter and sort.
 * @param count     Number of valid entries in @p flights.
 * @param observer  Where the viewer is; distances are measured from here.
 * @return Number of flights kept, at the front of @p flights.
 */
size_t select_airborne_by_distance(Flight* flights, size_t count, GeoPoint observer);

/**
 * @brief The aircraft's position as a GeoPoint.
 *
 * @param flight  Aircraft to read.
 * @return Its latitude and longitude (NaN if unknown).
 */
GeoPoint flight_position(const Flight& flight);
