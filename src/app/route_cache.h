// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_cache.h
 * @brief Remembered route lookups, by callsign. See lookup_cache.h.
 */
#pragma once

#include "app/flight.h"
#include "app/lookup_cache.h"
#include "app/route_record.h"

/** A small, fixed-capacity cache of routes by callsign. */
using RouteCache = LookupCache<RouteRecord, flight_limits::kCallsignSize>;
