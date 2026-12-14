// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file aircraft_cache.h
 * @brief Remembered aircraft lookups, by ICAO 24-bit address. See lookup_cache.h.
 */
#pragma once

#include "app/flight.h"
#include "app/lookup_cache.h"

/** A small, fixed-capacity cache of AircraftInfo by ICAO 24-bit address. */
using AircraftCache = LookupCache<AircraftInfo, flight_limits::kIcao24Size>;
