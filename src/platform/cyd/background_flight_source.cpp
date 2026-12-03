// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file background_flight_source.cpp
 * @brief FreeRTOS task wrapper around OpenSkyFetcher. See background_flight_source.h.
 */
#include "platform/cyd/background_flight_source.h"

#include <Arduino.h>  // Serial, millis(), ESP

#include <algorithm>  // std::min

#include "app/flight_list.h"  // is_shown
#include "platform/cyd/platform_config.h"

/**
 * @brief Stores the fetcher and enricher. The task isn't created until start().
 */
BackgroundFlightSource::BackgroundFlightSource(OpenSkyFetcher& fetcher, FlightEnricher& enricher)
    : fetcher_(fetcher), enricher_(enricher) {}

/**
 * @brief Creates the fetch task on the core and priority chosen in platform_config.h.
 */
bool BackgroundFlightSource::start() {
    const BaseType_t created = xTaskCreatePinnedToCore(
        task_entry, platform_cfg::kFetchTaskName, platform_cfg::kFetchTaskStackBytes, this,
        platform_cfg::kFetchTaskPriority, &task_, platform_cfg::kFetchTaskCore);
    if (created != pdPASS) {
        task_ = nullptr;
        return false;
    }
    return true;
}

/**
 * @brief Wakes the fetch task, unless it is busy or its last result is still waiting.
 *
 * try_start() is what drops the duplicate requests. The notification is a lightweight
 * FreeRTOS wake-up flag: cheaper than a queue, and enough for "go fetch now".
 */
void BackgroundFlightSource::request_refresh() {
    if (task_ != nullptr && refresh_.try_start()) {
        xTaskNotifyGive(task_);
    }
}

/**
 * @brief Collects the finished fetch, copying its flights out. See flight_source.h.
 *
 * Reading flights_ here is safe: take() returning kUpdated means the task has finished
 * writing it and won't touch it again until the next try_start().
 */
FetchStatus BackgroundFlightSource::poll(Flight* out, size_t max_flights, size_t* count) {
    const FetchStatus status = refresh_.take();
    if (status == FetchStatus::kUpdated) {
        const size_t n = std::min(count_, max_flights);
        for (size_t i = 0; i < n; ++i) {
            out[i] = flights_[i];
        }
        *count = n;
    }
    return status;
}

/**
 * @brief Task entry point: FreeRTOS wants a plain function, so this forwards to run().
 *
 * @param self  The BackgroundFlightSource that created the task.
 */
void BackgroundFlightSource::task_entry(void* self) {
    static_cast<BackgroundFlightSource*>(self)->run();
}

/**
 * @brief The fetch task: sleeps until woken, fetches, publishes the result, repeats forever.
 */
void BackgroundFlightSource::run() {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);  // sleep until request_refresh() wakes us

        size_t count = 0;
        if (fetcher_.fetch(millis(), flights_, app_cfg::kMaxFlights, &count)) {
            // Add the routes we already remember. Instant, so the list can be shown right away.
            enricher_.apply_cached(flights_, count, millis());
            count_ = count;

            // Aircraft on the ground (or without a position) are in range but get no card, so
            // report both numbers: the card count is the second one. Also how many have routes.
            size_t shown = 0;
            size_t with_route = 0;
            for (size_t i = 0; i < count; ++i) {
                if (is_shown(flights_[i])) {
                    ++shown;
                    if (flights_[i].route.known) {
                        ++with_route;
                    }
                }
            }
            Serial.printf("OpenSky: %u aircraft in range, %u in the air, %u with routes (free heap %u bytes)\n",
                          static_cast<unsigned>(count), static_cast<unsigned>(shown),
                          static_cast<unsigned>(with_route), static_cast<unsigned>(ESP.getFreeHeap()));
            refresh_.finish(FetchStatus::kUpdated);  // publishes flights_ and count_ to poll()

            // Now, with the cards already on screen, spend the slow time looking up routes for
            // new callsigns. They appear on the next refresh. This only READS flights_: the UI
            // thread may be copying it out right now, and nothing writes it until the next
            // fetch, which this same task starts only after this returns.
            enricher_.fill_cache(flights_, count, millis());
            Serial.printf("Routes: lookups finished (free heap %u bytes)\n", static_cast<unsigned>(ESP.getFreeHeap()));
        } else {
            Serial.printf("OpenSky: fetch failed (free heap %u bytes)\n", static_cast<unsigned>(ESP.getFreeHeap()));
            refresh_.finish(FetchStatus::kFailed);
        }
    }
}
