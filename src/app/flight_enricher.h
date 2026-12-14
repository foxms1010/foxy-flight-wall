// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_enricher.h
 * @brief Fills in each flight's route, airline and aircraft, without making the viewer wait.
 *
 * Routes come from the VRS route files, airlines and aircraft from adsbdb. Every lookup is a
 * separate HTTPS request, and on the CYD a new connection takes many seconds (the TLS
 * handshake is slow). So enrichment is split in two, and the caller decides when to do each:
 *   - apply_cached(): copies answers that are already remembered into the flights. Instant, no
 *     network. Do this before showing a list.
 *   - fill_cache(): looks up a few new ones, the closest aircraft first, and remembers the
 *     answers. Slow. Do this after the list has been shown; they appear the next time
 *     apply_cached() runs, on the following refresh.
 *
 * fill_cache() blocks (it makes HTTP requests): run it in the background task, never in the UI
 * loop.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/adsbdb_client.h"
#include "app/aircraft_cache.h"
#include "app/airline_cache.h"
#include "app/flight.h"
#include "app/geo.h"
#include "app/route_cache.h"
#include "app/vrs_client.h"

/** Adds route and aircraft information to flights. */
class FlightEnricher {
public:
    /**
     * @param routes                Used for route lookups. Must outlive the enricher.
     * @param adsbdb                Used for airline and aircraft lookups. Must outlive the enricher.
     * @param route_cache           Remembers routes between passes. Must outlive the enricher.
     * @param airline_cache         Remembers airlines between passes. Must outlive the enricher.
     * @param aircraft_cache        Remembers aircraft between passes. Must outlive the enricher.
     * @param max_lookups_per_pass  Most requests of each of the three kinds per fill_cache().
     * @param observer              Where the viewer is; "closest" is measured from here.
     */
    FlightEnricher(VrsClient& routes, AdsbdbClient& adsbdb, RouteCache& route_cache, AirlineCache& airline_cache,
                   AircraftCache& aircraft_cache, size_t max_lookups_per_pass, GeoPoint observer);

    /**
     * @brief Copies remembered routes, airlines and aircraft into the flights. Instant; makes
     *        no requests.
     *
     * Only flights that get a card (see is_shown() in flight_list.h) are touched. Routes and
     * airlines need an airline callsign, an aircraft needs an ICAO address. route.checked is
     * set once it is certain whether there is an airline: its lookup has answered, or the
     * callsign isn't an airline's.
     *
     * @param flights  Flights to fill in, in any order. Changed in place.
     * @param count    Number of entries in @p flights.
     * @param now_ms   Current time, for the cache's expiry.
     */
    void apply_cached(Flight* flights, size_t count, uint32_t now_ms);

    /**
     * @brief Looks up new routes, then airlines, then aircraft, and remembers the answers.
     *        Slow; blocks.
     *
     * Up to the per-pass budget for each kind, picks the closest shown flight with nothing
     * remembered, looks it up, and remembers the answer (including "unknown", so it isn't asked
     * again). A failed lookup (no network, server error) ends the lookups on that service and
     * remembers nothing, so it is retried on the next pass instead of hammering a service that
     * isn't answering. Routes go first so that each service's requests are together and share
     * a connection.
     *
     * The flights are only read, never changed: new answers reach them through apply_cached().
     *
     * @param flights  Flights to choose from. Read only.
     * @param count    Number of entries in @p flights.
     * @param now_ms   Current time, recorded in the cache.
     */
    void fill_cache(const Flight* flights, size_t count, uint32_t now_ms);

    /**
     * @brief Moves the point "closest" is measured from. Call from the same thread as
     *        fill_cache().
     *
     * @param observer  Where the viewer now is.
     */
    void set_observer(GeoPoint observer) { observer_ = observer; }

private:
    template <typename Cache, typename Value, typename Key>
    const Flight* closest_miss(const Flight* flights, size_t count, uint32_t now_ms, const Cache& cache,
                               bool (*wants)(const Flight&), Key key) const;

    template <typename Cache, typename Value, typename Key, typename Lookup>
    bool fill(const Flight* flights, size_t count, uint32_t now_ms, Cache& cache, bool (*wants)(const Flight&),
              Key key, Lookup lookup);

    VrsClient& routes_;
    AdsbdbClient& adsbdb_;
    RouteCache& route_cache_;
    AirlineCache& airline_cache_;
    AircraftCache& aircraft_cache_;
    size_t max_lookups_;
    GeoPoint observer_;
};
