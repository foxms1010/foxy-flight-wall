// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file demo_flight_source.h
 * @brief A FlightSource that serves the built-in demo response (demo_flights.h).
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"
#include "app/flight_source.h"

/**
 * @brief Serves the saved Atlanta OpenSky response, parsed fresh on every refresh.
 *
 * Needs no network, so it works in the simulator, in tests and on the CYD before live fetching
 * exists. A refresh "finishes" immediately: the next poll() after request_refresh() returns
 * kUpdated.
 */
class DemoFlightSource : public FlightSource {
public:
    /** @copydoc FlightSource::request_refresh */
    void request_refresh() override;

    /** @copydoc FlightSource::poll */
    FetchStatus poll(Flight* out, size_t max_flights, size_t* count) override;

private:
    bool refresh_requested_ = false;  ///< True from request_refresh() until the next poll().
};
