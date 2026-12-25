// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file background_flight_source.h
 * @brief A FlightSource that runs OpenSky fetches in a FreeRTOS task, off the UI loop.
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <cstddef>  // size_t

#include "app/app.h"  // app_cfg::kMaxFlights
#include "app/async_refresh.h"
#include "app/flight.h"
#include "app/flight_enricher.h"
#include "app/flight_source.h"
#include "app/network_scanner.h"
#include "app/opensky_fetcher.h"
#include "platform/esp32/esp32_http_client.h"

/**
 * @brief Fetches flights, and looks up their airlines and routes, on a separate task so the
 *        cards keep rotating and touch keeps working while slow Wi-Fi or HTTPS requests run.
 *
 * request_refresh() wakes the task and returns at once; the task runs the (blocking) fetcher;
 * poll() hands over the result when it's ready. The two sides coordinate through AsyncRefresh,
 * which is unit-tested on the desktop. Asking for a refresh while one is already running, or
 * whose result hasn't been collected, is ignored.
 *
 * The task publishes each list as soon as it is fetched (with the routes already remembered),
 * and only then spends its time on route lookups for the next refresh. A refresh requested
 * during those lookups starts as soon as they finish.
 *
 * Holds about 11 KB of flight data, so create one instance with static storage.
 */
class BackgroundFlightSource : public FlightSource, public NetworkScanner {
public:
    /**
     * @param fetcher   Does the actual fetching. Must outlive this object, and nothing else may
     *                  call it while this object's task is running.
     * @param enricher  Adds airline and route to each fetched list. Same rules as @p fetcher.
     * @param http      The client both use; told which network to join.
     */
    BackgroundFlightSource(OpenSkyFetcher& fetcher, FlightEnricher& enricher, Esp32HttpClient& http);

    /**
     * @brief Creates the fetch task. Call once, before the first request_refresh().
     *
     * @return True if the task was created; false if there was not enough memory.
     */
    bool start();

    /** @copydoc FlightSource::request_refresh */
    void request_refresh() override;

    /** @copydoc FlightSource::poll */
    FetchStatus poll(Flight* out, size_t max_flights, size_t* count) override;

    /** @copydoc FlightSource::configure */
    void configure(const SearchSettings& settings) override;

    /** @copydoc FlightSource::set_networks */
    void set_networks(const NetworkEntry* networks, size_t count) override;

    /** @copydoc NetworkScanner::start_scan */
    void start_scan() override;

    /** @copydoc NetworkScanner::scan_result */
    bool scan_result(ScanList* out) override;

    /** @copydoc FlightSource::connected_network */
    int connected_network() const override { return networks_pending_ ? -1 : http_.connected_network(); }

    /** @copydoc FlightSource::link_state */
    LinkState link_state() const override {
        return networks_pending_ ? LinkState::kConnecting : http_.link_state();
    }

    /** @copydoc FlightSource::network_failed */
    bool network_failed(int index) const override { return !networks_pending_ && http_.network_failed(index); }

private:
    uint32_t apply_settings();
    bool settings_changed_since(uint32_t version);
    static void task_entry(void* self);
    void run();

    OpenSkyFetcher& fetcher_;                    ///< Does the fetching.
    Esp32HttpClient& http_;                        ///< Its network connection.
    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;  ///< Guards the two fields below.
    SearchSettings pending_{};                   ///< Latest settings from the UI thread.
    uint32_t pending_version_ = 0;               ///< Counts configure() and set_networks() calls.
    NetworkEntry pending_networks_[book_cfg::kMaxNetworks] = {};  ///< Latest list from the UI.
    size_t pending_network_count_ = 0;           ///< Entries in it.
    bool networks_changed_ = false;              ///< The task hasn't taken it yet.
    NetworkEntry networks_[book_cfg::kMaxNetworks] = {};  ///< The task's own copy, for http_.
    std::atomic<bool> networks_pending_{false};  ///< A new list isn't in use yet: no status for it.
    std::atomic<bool> fetch_wanted_{false};      ///< request_refresh() asked for a fetch.
    std::atomic<bool> scan_wanted_{false};       ///< start_scan() asked for a scan.
    std::atomic<bool> scan_done_{false};         ///< scan_ holds a finished result.
    ScanList scan_{};                            ///< Written by the task while not scan_done_.
    FlightEnricher& enricher_;                   ///< Adds airline and route to the fetched list.
    AsyncRefresh refresh_;                       ///< Whose turn it is: UI loop or fetch task.
    TaskHandle_t task_ = nullptr;                ///< The fetch task, once started.
    Flight flights_[app_cfg::kMaxFlights] = {};  ///< Result of the last fetch. Written by the task
                                                 ///< only while busy, read by poll() only when ready.
    size_t count_ = 0;                           ///< Number of valid entries in flights_.
};
