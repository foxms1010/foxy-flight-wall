// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_enricher.cpp
 * @brief Enrichment: apply remembered answers, and fill the caches with a lookup budget.
 *        See flight_enricher.h.
 */
#include "app/flight_enricher.h"

#include <cstring>  // memcpy

#include "app/flight_list.h"  // is_shown, flight_position
#include "app/route_check.h"  // apply_route

namespace {

/**
 * @brief Whether a flight can have a route and an airline: it gets a card and has an airline
 *        callsign.
 *
 * @param flight  Aircraft to check.
 * @return True if worth asking about.
 */
bool wants_route(const Flight& flight) {
    return is_shown(flight) && is_airline_callsign(flight.callsign);
}

/** The three-letter airline code at the start of an airline callsign, as a cache key. */
struct AirlineCode {
    char text[route_cfg::kAirlineCodeSize];  ///< The code.
    operator const char*() const { return text; }
};

/**
 * @brief Takes the airline code from a flight's callsign.
 *
 * @param flight  A flight with an airline callsign.
 * @return Its code.
 */
AirlineCode airline_code(const Flight& flight) {
    AirlineCode code{};
    memcpy(code.text, flight.callsign, sizeof(code.text) - 1);
    return code;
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
FlightEnricher::FlightEnricher(VrsClient& routes, AdsbdbClient& adsbdb, RouteCache& route_cache,
                               AirlineCache& airline_cache, AircraftCache& aircraft_cache,
                               size_t max_lookups_per_pass, GeoPoint observer)
    : routes_(routes), adsbdb_(adsbdb), route_cache_(route_cache), airline_cache_(airline_cache),
      aircraft_cache_(aircraft_cache), max_lookups_(max_lookups_per_pass), observer_(observer) {}

/**
 * @brief Copies remembered answers into the flights. See flight_enricher.h.
 */
void FlightEnricher::apply_cached(Flight* flights, size_t count, uint32_t now_ms) {
    for (size_t i = 0; i < count; ++i) {
        Flight& flight = flights[i];
        if (wants_route(flight)) {
            RouteRecord record{};
            if (route_cache_.get(flight.callsign, now_ms, &record) == CacheResult::kKnown) {
                apply_route(record, flight_position(flight), flight.heading_deg, &flight.route);
            }
            AirlineInfo airline{};
            const CacheResult result = airline_cache_.get(airline_code(flight), now_ms, &airline);
            if (result == CacheResult::kKnown) {
                memcpy(flight.route.airline, airline.name, sizeof(flight.route.airline));
            }
            flight.route.checked = (result != CacheResult::kMiss);  // answered, found or not
        } else if (is_shown(flight)) {
            flight.route.checked = true;  // not an airline flight: there is nothing to ask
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
 * @brief Looks up one kind of thing, closest flights first, within the budget.
 *
 * The "closest uncached" search runs once per lookup, so the cost is (lookups x flights), a
 * few hundred operations: nothing next to one HTTPS request.
 *
 * @param flights  Flights to choose from.
 * @param count    Number of entries in @p flights.
 * @param now_ms   Current time.
 * @param cache    Where answers of this kind are remembered.
 * @param wants    Which flights can be looked up.
 * @param key      The flight's key in @p cache.
 * @param lookup   Asks the service about a key and fills in the answer.
 * @return False if a lookup failed, so the service shouldn't be asked anything more now.
 */
template <typename Cache, typename Value, typename Key, typename Lookup>
bool FlightEnricher::fill(const Flight* flights, size_t count, uint32_t now_ms, Cache& cache,
                          bool (*wants)(const Flight&), Key key, Lookup lookup) {
    for (size_t lookups = 0; lookups < max_lookups_; ++lookups) {
        const Flight* next = closest_miss<Cache, Value>(flights, count, now_ms, cache, wants, key);
        if (next == nullptr) {
            break;
        }
        Value value{};
        const LookupResult result = lookup(key(*next), &value);
        if (result == LookupResult::kFailed) {
            return false;
        }
        if (result == LookupResult::kFound) {
            cache.put_known(key(*next), value, now_ms);
        } else {
            cache.put_unknown(key(*next), now_ms);  // remember, so it isn't asked again
        }
    }
    return true;
}

/**
 * @brief Looks up unremembered routes, then airlines, then aircraft. See flight_enricher.h.
 */
void FlightEnricher::fill_cache(const Flight* flights, size_t count, uint32_t now_ms) {
    const auto callsign = [](const Flight& f) -> const char* { return f.callsign; };
    const auto icao24 = [](const Flight& f) -> const char* { return f.icao24; };

    fill<RouteCache, RouteRecord>(flights, count, now_ms, route_cache_, wants_route, callsign,
                                  [this](const char* key, RouteRecord* out) { return routes_.lookup(key, out); });

    // Airlines and aircraft are both on adsbdb: if it stops answering, leave it alone.
    const bool answering = fill<AirlineCache, AirlineInfo>(
        flights, count, now_ms, airline_cache_, wants_route, airline_code,
        [this](const char* key, AirlineInfo* out) { return adsbdb_.lookup_airline(key, out); });
    if (!answering) {
        return;
    }
    fill<AircraftCache, AircraftInfo>(
        flights, count, now_ms, aircraft_cache_, wants_aircraft, icao24,
        [this](const char* key, AircraftInfo* out) { return adsbdb_.lookup_aircraft(key, out); });
}
