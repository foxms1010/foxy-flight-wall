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
#include "app/flight_source.h"
#include "app/opensky_fetcher.h"

/**
 * @brief Fetches flights on a separate task so the cards keep rotating and touch keeps working
 *        while a slow Wi-Fi or HTTPS request is in progress.
 *
 * request_refresh() wakes the task and returns at once; the task runs the (blocking) fetcher;
 * poll() hands over the result when it's ready. The two sides coordinate through AsyncRefresh,
 * which is unit-tested on the desktop. Asking for a refresh while one is already running, or
 * whose result hasn't been collected, is ignored.
 *
 * Holds about 9 KB of flight data, so create one instance with static storage.
 */
class BackgroundFlightSource : public FlightSource {
public:
    /**
     * @param fetcher  Does the actual fetching. Must outlive this object, and nothing else may
     *                 call it while this object's task is running.
     */
    explicit BackgroundFlightSource(OpenSkyFetcher& fetcher);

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
    AsyncRefresh refresh_;                       ///< Whose turn it is: UI loop or fetch task.
    TaskHandle_t task_ = nullptr;                ///< The fetch task, once started.
    Flight flights_[app_cfg::kMaxFlights] = {};  ///< Result of the last fetch. Written by the task
                                                 ///< only while busy, read by poll() only when ready.
    size_t count_ = 0;                           ///< Number of valid entries in flights_.
};
