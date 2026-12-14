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

/**
 * @brief Whether a flight is a candidate for aircraft lookup: it gets a card and has an address.
 *
 * @param flight  Aircraft to check.
 * @return True if worth asking about.
 */
bool wants_aircraft(const Flight& flight) {
    return is_shown(flight) && flight.icao24[0] != '\0';
}

}  // namespace

/**
 * @brief Stores the collaborators and settings. No requests until fill_cache().
 */
FlightEnricher::FlightEnricher(AdsbdbClient& client, RouteCache& cache, AircraftCache& aircraft_cache,
                               size_t max_lookups_per_pass, GeoPoint observer)
    : client_(client), cache_(cache), aircraft_cache_(aircraft_cache), max_lookups_(max_lookups_per_pass),
      observer_(observer) {}

/**
 * @brief Copies remembered routes and aircraft into the flights. See flight_enricher.h.
 */
void FlightEnricher::apply_cached(Flight* flights, size_t count, uint32_t now_ms) {
    for (size_t i = 0; i < count; ++i) {
        Flight& flight = flights[i];
        if (wants_route(flight)) {
            const CacheResult result = cache_.get(flight.callsign, now_ms, &flight.route);
            flight.route.checked = (result != CacheResult::kMiss);  // answered, found or not
        }
        if (wants_aircraft(flight)) {
            aircraft_cache_.get(flight.icao24, now_ms, &flight.aircraft);  // fills it on a hit
        }
    }
}

/**
 * @brief Returns the closest flight that wants a lookup and has nothing remembered.
 *
 * @param flights  Flights to choose from.
 * @param count    Number of entries in @p flights.
 * @param now_ms   Current time.
 * @param cache    Where answers of this kind are remembered.
 * @param wants    Which flights can be looked up.
 * @param key      The flight's key in @p cache.
 * @return The flight, or nullptr if every candidate is already remembered.
 */
template <typename Cache, typename Value, typename Key>
const Flight* FlightEnricher::closest_miss(const Flight* flights, size_t count, uint32_t now_ms, const Cache& cache,
                                           bool (*wants)(const Flight&), Key key) const {
    const Flight* best = nullptr;
    double best_km = 0.0;
    for (size_t i = 0; i < count; ++i) {
        if (!wants(flights[i])) {
            continue;
        }
        Value ignored{};
        if (cache.get(key(flights[i]), now_ms, &ignored) != CacheResult::kMiss) {
            continue;  // already known, or already known to be unknown
        }
        const double km = geo::distance_km(observer_, flight_position(flights[i]));
        if (best == nullptr || km < best_km) {
            best = &flights[i];
            best_km = km;
        }
    }
    return best;
}

/**
 * @brief Looks up the closest unremembered routes, then aircraft, within the budget.
 *        See flight_enricher.h.
 *
 * The "closest uncached" search runs once per lookup, so the cost is (lookups x flights), a
 * few hundred operations: nothing next to one HTTPS request.
 */
void FlightEnricher::fill_cache(const Flight* flights, size_t count, uint32_t now_ms) {
    const auto callsign = [](const Flight& f) -> const char* { return f.callsign; };
    for (size_t lookups = 0; lookups < max_lookups_; ++lookups) {
        const Flight* next = closest_miss<RouteCache, FlightRoute>(flights, count, now_ms, cache_, wants_route,
                                                                   callsign);
        if (next == nullptr) {
            break;
        }
        FlightRoute route{};
        const LookupResult result = client_.lookup(next->callsign, &route);
        if (result == LookupResult::kFailed) {
            return;  // the service isn't answering: stop now, and retry on the next pass
        }
        if (result == LookupResult::kFound) {
            cache_.put_known(next->callsign, route, now_ms);
        } else {
            cache_.put_unknown(next->callsign, now_ms);  // remember, so it isn't asked again
        }
    }

    const auto icao24 = [](const Flight& f) -> const char* { return f.icao24; };
    for (size_t lookups = 0; lookups < max_lookups_; ++lookups) {
        const Flight* next = closest_miss<AircraftCache, AircraftInfo>(flights, count, now_ms, aircraft_cache_,
                                                                       wants_aircraft, icao24);
        if (next == nullptr) {
            return;
        }
        AircraftInfo info{};
        const LookupResult result = client_.lookup_aircraft(next->icao24, &info);
        if (result == LookupResult::kFailed) {
            return;
        }
        if (result == LookupResult::kFound) {
            aircraft_cache_.put_known(next->icao24, info, now_ms);
        } else {
            aircraft_cache_.put_unknown(next->icao24, now_ms);
        }
    }
}
