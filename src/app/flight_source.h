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
#include "app/address_book.h"
#include "app/geo.h"

/** What poll() found. */
enum class FetchStatus {
    kNothingNew,  ///< No refresh has finished since the last poll() (or none was requested).
    kUpdated,     ///< A refresh finished; the new flight list was written to the caller's array.
    kFailed,      ///< A refresh finished with an error (for example no network). Keep the old list.
};

/** Whether the source's network connection is usable. */
enum class LinkState {
    kConnecting,  ///< Still trying for the first time since the networks or choice changed.
    kUp,          ///< Connected.
    kDown,        ///< Couldn't connect, or the connection was lost.
};

/** Where to look for aircraft, and over which network. */
struct SearchSettings {
    GeoPoint observer;  ///< Centre of the search; distances are measured from here.
    double radius_km;   ///< How far out to look.
    int network;        ///< Which saved network to use, or -1 for any.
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
     * @brief Changes where to look. Applies to refreshes finished from now on.
     *
     * Sources with fixed data (the demo) ignore it.
     *
     * @param settings  The new search.
     */
    virtual void configure(const SearchSettings& settings) { (void)settings; }

    /**
     * @brief Gives the source the networks it may join, in the order SearchSettings::network
     *        refers to them. Sources without a network ignore it.
     *
     * @param networks  Copy what is needed: the array may change after the call.
     * @param count     Number of entries.
     */
    virtual void set_networks(const NetworkEntry* networks, size_t count) {
        (void)networks;
        (void)count;
    }

    /** @return Index of the saved network in use, or -1 if not known. */
    virtual int connected_network() const { return -1; }

    /** @return State of the network connection. A source that needs none is always up. */
    virtual LinkState link_state() const { return LinkState::kUp; }

    /**
     * @param index  Position in the list given to set_networks().
     * @return True if the last attempt to join that network failed.
     */
    virtual bool network_failed(int /*index*/) const { return false; }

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
