// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file route_cache.h
 * @brief Remembers route lookups by callsign, so each callsign is asked about once.
 *
 * A fixed-size table with no heap use. Both answers are kept: a route that was found, and
 * "adsbdb doesn't know this callsign" (so private and unlisted flights aren't asked about on
 * every refresh). Entries expire, because airlines reuse a callsign for different routes on
 * different days.
 *
 * Pure logic: the time is a parameter, and expiry is correct across the 32-bit millisecond
 * clock wrapping to 0.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/flight.h"

/** What a cache lookup found. */
enum class CacheResult {
    kMiss,     ///< Nothing remembered (never asked, or the entry expired). Worth looking up.
    kKnown,    ///< A route is remembered; it was copied out.
    kUnknown,  ///< "No such callsign" is remembered. Don't ask again yet.
};

/** A small, fixed-capacity cache of FlightRoute by callsign. */
class RouteCache {
public:
    /** Most callsigns remembered at once. When full, the oldest entry is replaced. */
    static constexpr size_t kCapacity = 32;

    /**
     * @param ttl_ms  How long an entry stays valid, in ms.
     */
    explicit RouteCache(uint32_t ttl_ms);

    /**
     * @brief Looks up a callsign.
     *
     * @param callsign  Flight callsign, such as "DAL1132".
     * @param now_ms    Current time.
     * @param route     Receives the route when the result is kKnown; cleared otherwise.
     * @return kKnown, kUnknown, or kMiss (including when the entry has expired).
     */
    CacheResult get(const char* callsign, uint32_t now_ms, FlightRoute* route) const;

    /**
     * @brief Remembers a route. Replaces any earlier entry for the callsign.
     *
     * @param callsign  Flight callsign.
     * @param route     The route to remember.
     * @param now_ms    Current time, recorded as when the entry was stored.
     */
    void put_known(const char* callsign, const FlightRoute& route, uint32_t now_ms);

    /**
     * @brief Remembers that the callsign is unknown. Replaces any earlier entry for it.
     *
     * @param callsign  Flight callsign.
     * @param now_ms    Current time.
     */
    void put_unknown(const char* callsign, uint32_t now_ms);

private:
    /** One remembered callsign. */
    struct Entry {
        bool used;                                         ///< False for an empty slot.
        bool known;                                        ///< True: route holds a route. False: remembered as unknown.
        char callsign[flight_limits::kCallsignSize];       ///< Key.
        FlightRoute route;                                 ///< The route, when known.
        uint32_t stored_ms;                                ///< When the entry was stored.
    };

    Entry* find(const char* callsign);
    const Entry* find(const char* callsign) const;
    Entry& slot_for(const char* callsign, uint32_t now_ms);
    void store(const char* callsign, const FlightRoute* route, uint32_t now_ms);

    uint32_t ttl_ms_;                ///< How long an entry stays valid.
    Entry entries_[kCapacity] = {};  ///< The table.
};
