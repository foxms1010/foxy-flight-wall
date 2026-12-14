// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_cache.h
 * @brief Remembered route lookups, by callsign. See lookup_cache.h.
 */
#pragma once

#include "app/flight.h"
#include "app/lookup_cache.h"

/** A small, fixed-capacity cache of FlightRoute by callsign. */
using RouteCache = LookupCache<FlightRoute, flight_limits::kCallsignSize>;
