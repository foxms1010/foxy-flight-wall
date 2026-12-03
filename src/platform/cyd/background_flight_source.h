// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file background_flight_source.h
 * @brief A FlightSource that runs OpenSky fetches in a FreeRTOS task, off the UI loop.
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstddef>  // size_t

#include "app/app.h"  // app_cfg::kMaxFlights
#include "app/async_refresh.h"
#include "app/flight.h"
#include "app/flight_enricher.h"
#include "app/flight_source.h"
#include "app/opensky_fetcher.h"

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
class BackgroundFlightSource : public FlightSource {
public:
    /**
     * @param fetcher   Does the actual fetching. Must outlive this object, and nothing else may
     *                  call it while this object's task is running.
     * @param enricher  Adds airline and route to each fetched list. Same rules as @p fetcher.
     */
    BackgroundFlightSource(OpenSkyFetcher& fetcher, FlightEnricher& enricher);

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

private:
    static void task_entry(void* self);
    void run();

    OpenSkyFetcher& fetcher_;                    ///< Does the fetching.
    FlightEnricher& enricher_;                   ///< Adds airline and route to the fetched list.
    AsyncRefresh refresh_;                       ///< Whose turn it is: UI loop or fetch task.
    TaskHandle_t task_ = nullptr;                ///< The fetch task, once started.
    Flight flights_[app_cfg::kMaxFlights] = {};  ///< Result of the last fetch. Written by the task
                                                 ///< only while busy, read by poll() only when ready.
    size_t count_ = 0;                           ///< Number of valid entries in flights_.
};
