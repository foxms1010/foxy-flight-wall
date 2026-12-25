// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file background_flight_source.cpp
 * @brief FreeRTOS task wrapper around OpenSkyFetcher. See background_flight_source.h.
 */
#include "platform/esp32/background_flight_source.h"

#include <Arduino.h>  // Serial, millis(), ESP

#include <algorithm>  // std::min

#include "app/flight_list.h"  // is_shown
#include "platform/esp32/esp32_config.h"

/**
 * @brief Stores the fetcher and enricher. The task isn't created until start().
 */
BackgroundFlightSource::BackgroundFlightSource(OpenSkyFetcher& fetcher, FlightEnricher& enricher,
                                               Esp32HttpClient& http)
    : fetcher_(fetcher), http_(http), enricher_(enricher) {}

/**
 * @brief Leaves the settings for the fetch task to pick up. See flight_source.h.
 */
void BackgroundFlightSource::configure(const SearchSettings& settings) {
    portENTER_CRITICAL(&lock_);
    pending_ = settings;
    ++pending_version_;
    portEXIT_CRITICAL(&lock_);
}

/**
 * @brief Leaves a new network list for the fetch task. See flight_source.h.
 */
void BackgroundFlightSource::set_networks(const NetworkEntry* networks, size_t count) {
    count = std::min(count, book_cfg::kMaxNetworks);
    portENTER_CRITICAL(&lock_);
    for (size_t i = 0; i < count; ++i) {
        pending_networks_[i] = networks[i];
    }
    pending_network_count_ = count;
    networks_changed_ = true;
    networks_pending_ = true;
    ++pending_version_;
    portEXIT_CRITICAL(&lock_);
}

/**
 * @brief Wakes the task to scan. See network_scanner.h.
 */
void BackgroundFlightSource::start_scan() {
    if (task_ == nullptr) {
        return;
    }
    scan_done_ = false;
    scan_wanted_ = true;
    xTaskNotifyGive(task_);
}

/**
 * @brief Hands over a finished scan. See network_scanner.h.
 */
bool BackgroundFlightSource::scan_result(ScanList* out) {
    if (!scan_done_) {
        return false;
    }
    *out = scan_;
    return true;
}

/**
 * @brief Fetch task: hands the latest settings to the fetcher, enricher and network.
 *
 * @return Which settings these were, for settings_changed_since().
 */
uint32_t BackgroundFlightSource::apply_settings() {
    portENTER_CRITICAL(&lock_);
    const SearchSettings settings = pending_;
    const uint32_t version = pending_version_;
    portEXIT_CRITICAL(&lock_);
    portENTER_CRITICAL(&lock_);
    const bool new_networks = networks_changed_;
    const size_t network_count = pending_network_count_;
    if (new_networks) {
        for (size_t i = 0; i < network_count; ++i) {
            networks_[i] = pending_networks_[i];
        }
        networks_changed_ = false;
    }
    portEXIT_CRITICAL(&lock_);
    if (new_networks) {
        http_.set_networks(networks_, network_count);
        networks_pending_ = false;
    }
    fetcher_.set_area(settings.observer, settings.radius_km);
    enricher_.set_observer(settings.observer);
    http_.select_network(settings.network);
    return version;
}

/**
 * @brief Whether configure() has been called since apply_settings() returned @p version.
 *
 * @param version  From apply_settings().
 * @return True if there are newer settings.
 */
bool BackgroundFlightSource::settings_changed_since(uint32_t version) {
    portENTER_CRITICAL(&lock_);
    const bool changed = pending_version_ != version;
    portEXIT_CRITICAL(&lock_);
    return changed;
}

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
        fetch_wanted_ = true;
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
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);  // sleep until there is something to do

        if (scan_wanted_.exchange(false)) {
            apply_settings();  // a new network list must be in place before it is used
            http_.scan(&scan_);
            scan_done_ = true;
        }
        if (!fetch_wanted_.exchange(false)) {
            continue;
        }

        size_t count = 0;
        bool fetched = false;
        uint32_t version = 0;
        do {  // if the area or network changes while fetching, the result is for the old one
            version = apply_settings();
            fetched = fetcher_.fetch(millis(), flights_, app_cfg::kMaxFlights, &count);
        } while (settings_changed_since(version));

        if (fetched) {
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
