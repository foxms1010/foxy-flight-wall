// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file demo_flight_source.cpp
 * @brief DemoFlightSource: serves the saved OpenSky response. See demo_flight_source.h.
 */
#include "app/demo_flight_source.h"

#include <cstring>  // strlen

#include "app/demo_details.h"
#include "app/demo_flights.h"
#include "app/opensky_parser.h"

/**
 * @brief Notes that a refresh was asked for. The demo data is already in memory, so there's
 *        nothing to wait for; poll() delivers it. See flight_source.h.
 */
void DemoFlightSource::request_refresh() {
    refresh_requested_ = true;  // repeated requests collapse into one refresh
}

/**
 * @brief Delivers the demo list once per request. See flight_source.h.
 *
 * Parses the response each time, as a live source would parse each fetch, so the rest of the
 * app is exercised the same way.
 */
FetchStatus DemoFlightSource::poll(Flight* out, size_t max_flights, size_t* count) {
    if (!refresh_requested_) {
        return FetchStatus::kNothingNew;
    }
    refresh_requested_ = false;  // report each refresh exactly once

    *count = parse_opensky_states(demo::kOpenSkyStatesJson, strlen(demo::kOpenSkyStatesJson), out,
                                  max_flights);
    demo::add_sample_details(out, *count);  // routes and aircraft a live lookup would add
    return FetchStatus::kUpdated;
}
