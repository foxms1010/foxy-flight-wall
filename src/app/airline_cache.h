// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file airline_cache.h
 * @brief Remembered airline lookups, by ICAO airline code. See lookup_cache.h.
 */
#pragma once

#include "app/lookup_cache.h"
#include "app/route_record.h"

/** A small, fixed-capacity cache of airlines by their three-letter code. */
using AirlineCache = LookupCache<AirlineInfo, route_cfg::kAirlineCodeSize>;
