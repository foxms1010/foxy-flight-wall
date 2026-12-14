// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file demo_details.h
 * @brief Sample routes and aircraft for some demo flights.
 *
 * OpenSky's response has no airline, route or aircraft type, and the demo has no network to
 * look them up. These samples let the simulator show a full card. They are made up: the
 * routes only have to fit where each aircraft is, and the owner names don't exist.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"

namespace demo {

/**
 * @brief Fills in the route and aircraft of every flight that has a sample.
 *
 * @param flights  Flights parsed from the demo response.
 * @param count    Number of entries in @p flights.
 */
void add_sample_details(Flight* flights, size_t count);

}  // namespace demo
