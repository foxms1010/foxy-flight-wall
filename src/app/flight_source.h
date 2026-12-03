// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_source.h
 * @brief Where the app gets its list of aircraft from, without caring how.
 *
 * Implementations: the built-in demo data (demo_flight_source.h) today; live OpenSky over
 * Wi-Fi later. The simulator and tests use sources that need no network.
 *
 * The interface is non-blocking on purpose. A live fetch can take seconds (Wi-Fi, TLS), and
 * the app's loop must keep rotating cards and reading touches meanwhile. So fetching is split
 * in two: request_refresh() starts work and returns at once, and poll() collects the result
 * whenever it is ready. A live implementation can fetch in a background task in between.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"

/** What poll() found. */
enum class FetchStatus {
    kNothingNew,  ///< No refresh has finished since the last poll() (or none was requested).
    kUpdated,     ///< A refresh finished; the new flight list was written to the caller's array.
    kFailed,      ///< A refresh finished with an error (for example no network). Keep the old list.
};

/** Supplies lists of aircraft. See the file comment for the two-step request/poll design. */
class FlightSource {
public:
    virtual ~FlightSource() = default;

    /**
     * @brief Starts getting a fresh list of aircraft. Returns immediately.
     *
     * Asking again while a refresh is still running is allowed and doesn't start a second
     * one. The result is collected with poll().
     */
    virtual void request_refresh() = 0;

    /**
     * @brief Collects the result of a finished refresh, if there is one.
     *
     * Reports each finished refresh exactly once: after a kUpdated or kFailed, further calls
     * return kNothingNew until the next refresh finishes. Never blocks.
     *
     * The list is raw: every aircraft the feed returned, unfiltered and unsorted.
     *
     * @param out          Array that receives the flights when the status is kUpdated.
     *                     Untouched otherwise.
     * @param max_flights  Capacity of @p out. A longer list is cut to this length.
     * @param count        Set to the number of flights written when the status is kUpdated.
     *                     Untouched otherwise.
     * @return What happened since the last poll().
     */
    virtual FetchStatus poll(Flight* out, size_t max_flights, size_t* count) = 0;
};
