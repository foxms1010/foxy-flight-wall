// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file demo_flights.h
 * @brief Built-in demo data: a real OpenSky response, and the viewer position to go with it.
 *
 * Lets the simulator and the CYD show real flights before live fetching exists. Replaced by a
 * live flight source (and the viewer's own location from secrets.h) in a later step.
 */
#pragma once

#include "app/geo.h"

namespace demo {

/**
 * Viewer position for the demo: Atlanta airport, the middle of the area the saved response
 * covers. A public landmark, not anyone's home, because this file is committed.
 */
constexpr GeoPoint kObserver{33.6407, -84.4277};

/** The saved OpenSky /api/states/all response, null-terminated. Defined in demo_flights.cpp. */
extern const char kOpenSkyStatesJson[];

}  // namespace demo
