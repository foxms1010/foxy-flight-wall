// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_cache.cpp
 * @brief Fixed-size route cache with expiry. See route_cache.h.
 */
#include "app/route_cache.h"

#include <cstring>  // strcmp, strncpy

/**
 * @brief Creates an empty cache. entries_ is zero-initialized, so every slot starts unused.
 */
RouteCache::RouteCache(uint32_t ttl_ms) : ttl_ms_(ttl_ms) {}

/**
 * @brief Finds the slot holding @p callsign, if any (expired or not).
 *
 * @param callsign  Key to look for.
 * @return The entry, or nullptr.
 */
RouteCache::Entry* RouteCache::find(const char* callsign) {
    for (Entry& e : entries_) {
        if (e.used && strcmp(e.callsign, callsign) == 0) {
            return &e;
        }
    }
    return nullptr;
}

/** Const overload of find(). */
const RouteCache::Entry* RouteCache::find(const char* callsign) const {
    for (const Entry& e : entries_) {
        if (e.used && strcmp(e.callsign, callsign) == 0) {
            return &e;
        }
    }
    return nullptr;
}

/**
 * @brief Chooses the slot to store @p callsign in.
 *
 * In order of preference: the slot it already occupies (so there is never a duplicate), an
 * empty slot, or the oldest entry. "Oldest" is the largest `now_ms - stored_ms`, which stays
 * correct when the clock wraps past 0.
 *
 * @param callsign  Key being stored.
 * @param now_ms    Current time.
 * @return The slot to overwrite.
 */
RouteCache::Entry& RouteCache::slot_for(const char* callsign, uint32_t now_ms) {
    if (Entry* existing = find(callsign)) {
        return *existing;
    }
    Entry* oldest = &entries_[0];
    uint32_t oldest_age = 0;
    for (Entry& e : entries_) {
        if (!e.used) {
            return e;  // an empty slot: nothing needs to be evicted
        }
        const uint32_t age = now_ms - e.stored_ms;
        if (age >= oldest_age) {
            oldest = &e;
            oldest_age = age;
        }
    }
    return *oldest;
}

/**
 * @brief Writes an entry. A null @p route stores an "unknown" answer.
 *
 * @param callsign  Key.
 * @param route     The route, or nullptr to remember "unknown".
 * @param now_ms    Current time.
 */
void RouteCache::store(const char* callsign, const FlightRoute* route, uint32_t now_ms) {
    Entry& e = slot_for(callsign, now_ms);
    e.used = true;
    e.known = (route != nullptr);
    strncpy(e.callsign, callsign, sizeof(e.callsign) - 1);
    e.callsign[sizeof(e.callsign) - 1] = '\0';
    e.route = (route != nullptr) ? *route : FlightRoute{};
    e.stored_ms = now_ms;
}

/**
 * @brief Looks up a callsign, treating expired entries as misses. See route_cache.h.
 *
 * `now_ms - stored_ms` is unsigned subtraction, which gives the right age even when the clock
 * has wrapped past 0 in between.
 */
CacheResult RouteCache::get(const char* callsign, uint32_t now_ms, FlightRoute* route) const {
    *route = FlightRoute{};
    const Entry* e = find(callsign);
    if (e == nullptr || (now_ms - e->stored_ms) >= ttl_ms_) {
        return CacheResult::kMiss;
    }
    if (!e->known) {
        return CacheResult::kUnknown;
    }
    *route = e->route;
    return CacheResult::kKnown;
}

/** Remembers a found route. See route_cache.h. */
void RouteCache::put_known(const char* callsign, const FlightRoute& route, uint32_t now_ms) {
    store(callsign, &route, now_ms);
}

/** Remembers that adsbdb doesn't know the callsign. See route_cache.h. */
void RouteCache::put_unknown(const char* callsign, uint32_t now_ms) {
    store(callsign, nullptr, now_ms);
}
