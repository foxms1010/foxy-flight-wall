// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_enricher.h
 * @brief Fills in each flight's route and aircraft details, without making the viewer wait for it.
 *
 * Every route lookup is a separate HTTPS request, and on the CYD each one can take many
 * seconds (the TLS handshake is slow). So enrichment is split in two, and the caller decides
 * when to do each:
 *   - apply_cached(): copies routes that are already remembered into the flights. Instant, no
 *     network. Do this before showing a list.
 *   - fill_cache(): looks up a few new callsigns, the closest aircraft first, and remembers
 *     the answers. Slow. Do this after the list has been shown; the new routes appear the next
 *     time apply_cached() runs, on the following refresh.
 *
 * fill_cache() blocks (it makes HTTP requests): run it in the background task, never in the UI
 * loop.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/adsbdb_client.h"
#include "app/aircraft_cache.h"
#include "app/flight.h"
#include "app/geo.h"
#include "app/route_cache.h"

/** Adds route and aircraft information to flights. */
class FlightEnricher {
public:
    /**
     * @param client                  Used for lookups. Must outlive the enricher.
     * @param cache                   Remembers routes between passes. Must outlive the enricher.
     * @param aircraft_cache          Remembers aircraft between passes. Must outlive the enricher.
     * @param max_lookups_per_pass    Most route requests, and separately most aircraft requests, per fill_cache().
     * @param observer                Where the viewer is; "closest" is measured from here.
     */
    FlightEnricher(AdsbdbClient& client, RouteCache& cache, AircraftCache& aircraft_cache,
                   size_t max_lookups_per_pass, GeoPoint observer);

    /**
     * @brief Copies remembered routes and aircraft into the flights. Instant; makes no requests.
     *
     * Only flights that get a card (see is_shown() in flight_list.h) are touched. A route needs
     * a callsign, an aircraft needs an ICAO address. An "unknown" answer leaves the fields empty
     * but still sets route.checked.
     *
     * @param flights  Flights to fill in, in any order. Changed in place.
     * @param count    Number of entries in @p flights.
     * @param now_ms   Current time, for the cache's expiry.
     */
    void apply_cached(Flight* flights, size_t count, uint32_t now_ms);

    /**
     * @brief Looks up new routes, then new aircraft, and remembers the answers. Slow; blocks.
     *
     * Up to the per-pass budget for each kind, picks the closest shown flight with nothing
     * remembered, looks it up, and remembers the answer (including "unknown", so it isn't asked
     * again). A failed lookup (no network, server error) ends the pass early and remembers
     * nothing, so it is retried on the next one instead of hammering a service that isn't
     * answering.
     *
     * The flights are only read, never changed: new routes reach them through apply_cached().
     *
     * @param flights  Flights to choose from. Read only.
     * @param count    Number of entries in @p flights.
     * @param now_ms   Current time, recorded in the cache.
     */
    void fill_cache(const Flight* flights, size_t count, uint32_t now_ms);

private:
    template <typename Cache, typename Value, typename Key>
    const Flight* closest_miss(const Flight* flights, size_t count, uint32_t now_ms, const Cache& cache,
                               bool (*wants)(const Flight&), Key key) const;

    AdsbdbClient& client_;
    RouteCache& cache_;
    AircraftCache& aircraft_cache_;
    size_t max_lookups_;
    GeoPoint observer_;
};
