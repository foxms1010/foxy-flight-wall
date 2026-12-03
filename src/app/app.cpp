// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.cpp
 * @brief Startup sequence and main loop, shared by every platform.
 *
 * Reaches hardware only through hal.h, so the same code runs in the simulator, in the
 * headless tests and on the device. Flights come from a FlightSource: the built-in demo data
 * unless a platform or test supplies another with app_use_flight_source().
 */
#include "app/app.h"

#include <lvgl.h>

#include <cstring>  // strcmp, strncpy

#include "app/carousel.h"
#include "app/demo_flight_source.h"
#include "app/demo_flights.h"
#include "app/flight.h"
#include "app/flight_card.h"
#include "app/flight_list.h"
#include "app/flight_source.h"
#include "app/geo.h"
#include "app/hal.h"
#include "app/interval_timer.h"

namespace {

FlightSource* s_override = nullptr;  ///< Source chosen with app_use_flight_source(), if any.
DemoFlightSource s_demo;             ///< Built-in source, used when there is no override.
FlightSource* s_source = nullptr;    ///< Source in use since app_setup().

Flight s_flights[app_cfg::kMaxFlights];  ///< Airborne flights, closest first. Fixed block, no heap.
size_t s_flight_count = 0;               ///< Valid entries in s_flights.
GeoPoint s_observer_setting = demo::kObserver;  ///< Viewer position chosen with app_set_observer().
GeoPoint s_observer{};                   ///< Where distances are measured from, fixed at app_setup().
Carousel s_carousel{};                   ///< Which flight is showing, and since when.
IntervalTimer s_poll_timer{};            ///< When to ask the source for fresh data.
FlightCardHandles s_card{};              ///< The on-screen card.

/**
 * @brief Puts the carousel's current flight on the card, or the "no flights" message.
 */
void show_current() {
    if (s_flight_count == 0) {
        flight_card_show_empty(s_card);
        return;
    }
    const Flight& flight = s_flights[s_carousel.index];
    flight_card_show(s_card, flight, geo::distance_km(s_observer, flight_position(flight)),
                     s_carousel.index, s_flight_count);
}

/**
 * @brief Click handler for the card: skips to the next flight right away.
 *
 * carousel_next() also restarts the timer, so the new card gets its full interval.
 *
 * @param e  LVGL event (unused; all state is in this file).
 */
void on_card_tap(lv_event_t* /*e*/) {
    if (carousel_next(s_carousel, hal_get_tick_ms())) {
        show_current();
    }
}

/**
 * @brief Finds an aircraft in the current list by its ICAO24 address.
 *
 * @param icao24  Address to look for.
 * @return Its position in s_flights, or 0 if it isn't there (show the closest instead).
 */
size_t index_of_aircraft(const char* icao24) {
    for (size_t i = 0; i < s_flight_count; ++i) {
        if (strcmp(s_flights[i].icao24, icao24) == 0) {
            return i;
        }
    }
    return 0;
}

/**
 * @brief Collects a finished refresh from the source, if there is one, and applies it.
 *
 * On an update: keeps the airborne flights, sorts them closest-first, and keeps showing the
 * same aircraft the viewer was looking at (which may have moved in the ordering), so the card
 * doesn't jump every poll. A failed refresh leaves everything as it was.
 */
void apply_source_result() {
    // Remember what's showing now, because polling overwrites s_flights.
    char current[flight_limits::kIcao24Size] = "";
    const bool had_flights = s_flight_count > 0;
    if (had_flights) {
        strncpy(current, s_flights[s_carousel.index].icao24, sizeof(current) - 1);
    }

    size_t received = 0;
    if (s_source->poll(s_flights, app_cfg::kMaxFlights, &received) != FetchStatus::kUpdated) {
        return;  // nothing new, or a failure: keep the old list on screen
    }

    s_flight_count = select_airborne_by_distance(s_flights, received, s_observer);
    if (had_flights && s_flight_count > 0) {
        // Same aircraft stays on screen and keeps its remaining time.
        carousel_replace(s_carousel, s_flight_count, index_of_aircraft(current));
    } else {
        // Nothing was showing before (or nothing is now): start fresh with a full interval.
        carousel_reset(s_carousel, s_flight_count, app_cfg::kCardIntervalMs, hal_get_tick_ms());
    }
    show_current();
}

}  // namespace

/**
 * @brief Chooses the viewer position. See app.h.
 */
void app_set_observer(GeoPoint observer) {
    s_observer_setting = observer;
}

/**
 * @brief Chooses the flight source. See app.h.
 */
void app_use_flight_source(FlightSource* source) {
    s_override = source;
}

/**
 * @brief Starts LVGL and the hardware, then asks the source for the first flights.
 *
 * Full contract in app.h. The order matters: LVGL must exist before the HAL registers a
 * display with it, and the display must exist before the card is drawn on it.
 *
 * @return True if the app is ready to run, false if the HAL could not start the hardware.
 */
bool app_setup() {
    lv_init();
    lv_tick_set_cb(hal_get_tick_ms);  // LVGL's timers and animations now run on the HAL clock

    if (!hal_init_display_and_input()) {
        return false;  // hal.h: after a failed init, build nothing; the platform decides what's next
    }

    s_source = (s_override != nullptr) ? s_override : &s_demo;
    s_observer = s_observer_setting;  // the demo viewer unless the platform set a real one
    s_flight_count = 0;
    const uint32_t now = hal_get_tick_ms();
    carousel_reset(s_carousel, 0, app_cfg::kCardIntervalMs, now);
    interval_timer_reset(s_poll_timer, app_cfg::kPollIntervalMs, now);

    s_card = flight_card_create(lv_screen_active());
    lv_obj_add_event_cb(s_card.root, on_card_tap, LV_EVENT_CLICKED, nullptr);  // tap anywhere on the card

    s_source->request_refresh();  // first data now; later refreshes follow the poll timer
    apply_source_result();        // instant for the demo source; a live one reports kNothingNew yet
    show_current();               // draws the "no flights" state if nothing has arrived
    return true;
}

/**
 * @brief One pass of the main loop: data refresh, card rotation, LVGL work, then a short sleep.
 *
 * Full contract in app.h.
 */
void app_loop() {
    const uint32_t now = hal_get_tick_ms();
    if (interval_timer_due(s_poll_timer, now)) {
        s_source->request_refresh();  // returns at once; the result arrives through poll()
    }
    apply_source_result();  // cheap when there's nothing new

    if (carousel_update(s_carousel, now)) {
        show_current();  // the current card's time is up
    }
    lv_timer_handler();  // LVGL redraws, reads the pointer and fires events (including taps) here
    // Sleeping through the HAL (not std::this_thread) is what lets the ESP32's Wi-Fi task run,
    // and what lets the fake clock advance in tests.
    hal_sleep_ms(app_cfg::kLoopSleepMs);
}
