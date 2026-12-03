// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_enricher.cpp
 * @brief Route enrichment: apply remembered routes, and fill the cache with a lookup budget.
 *        See flight_enricher.h.
 */
#include "app/flight_enricher.h"

#include "app/flight_list.h"  // is_shown, flight_position

namespace {

/**
 * @brief Whether a flight is a candidate for route lookup: it gets a card and has a callsign.
 *
 * @param flight  Aircraft to check.
 * @return True if worth asking about.
 */
bool wants_route(const Flight& flight) {
    return is_shown(flight) && flight.callsign[0] != '\0';
}

}  // namespace

/**
 * @brief Stores the collaborators and settings. No requests until fill_cache().
 */
FlightEnricher::FlightEnricher(AdsbdbClient& client, RouteCache& cache, size_t max_lookups_per_pass,
                               GeoPoint observer)
    : client_(client), cache_(cache), max_lookups_(max_lookups_per_pass), observer_(observer) {}

/**
 * @brief Copies remembered routes into the flights. See flight_enricher.h.
 */
void FlightEnricher::apply_cached(Flight* flights, size_t count, uint32_t now_ms) {
    for (size_t i = 0; i < count; ++i) {
        if (wants_route(flights[i])) {
            cache_.get(flights[i].callsign, now_ms, &flights[i].route);  // fills the route on a hit
        }
    }
}

/**
 * @brief Looks up the closest unremembered callsigns, within the budget. See flight_enricher.h.
 *
 * The "closest uncached" search runs once per lookup, so the cost is (lookups x flights), a
 * few hundred operations: nothing next to one HTTPS request.
 */
void FlightEnricher::fill_cache(const Flight* flights, size_t count, uint32_t now_ms) {
    for (size_t lookups = 0; lookups < max_lookups_; ++lookups) {
        size_t best = count;  // "none found yet"
        double best_km = 0.0;
        for (size_t i = 0; i < count; ++i) {
            if (!wants_route(flights[i])) {
                continue;
            }
            FlightRoute ignored{};
            if (cache_.get(flights[i].callsign, now_ms, &ignored) != CacheResult::kMiss) {
                continue;  // already known, or already known to be unknown
            }
            const double km = geo::distance_km(observer_, flight_position(flights[i]));
            if (best == count || km < best_km) {
                best = i;
                best_km = km;
            }
        }
        if (best == count) {
            return;  // every candidate is already remembered
        }

        FlightRoute route{};
        const RouteLookup result = client_.lookup(flights[best].callsign, &route);
        if (result == RouteLookup::kFailed) {
            return;  // the service isn't answering: stop now, and retry on the next pass
        }
        if (result == RouteLookup::kFound) {
            cache_.put_known(flights[best].callsign, route, now_ms);
        } else {
            cache_.put_unknown(flights[best].callsign, now_ms);  // remember, so it isn't asked again
        }
    }
}
