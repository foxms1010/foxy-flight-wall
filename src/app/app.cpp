// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.cpp
 * @brief Startup sequence and main loop, shared by every platform.
 *
 * Reaches hardware only through hal.h, so the same code runs in the simulator, in the
 * headless tests and on the device. For now the flights come from built-in demo data; a live
 * source will replace that without changing the card or carousel.
 */
#include "app/app.h"

#include <lvgl.h>

#include <cstring>  // strlen

#include "app/carousel.h"
#include "app/demo_flights.h"
#include "app/flight.h"
#include "app/flight_card.h"
#include "app/flight_list.h"
#include "app/geo.h"
#include "app/hal.h"
#include "app/opensky_parser.h"

namespace {

Flight s_flights[app_cfg::kMaxFlights];  ///< Airborne flights, closest first. Fixed block, no heap.
size_t s_flight_count = 0;               ///< Valid entries in s_flights.
GeoPoint s_observer{};                   ///< Where distances are measured from.
Carousel s_carousel{};                   ///< Which flight is showing, and since when.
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
 * @brief Loads the demo flights: parse, keep the airborne ones, sort closest-first.
 */
void load_demo_flights() {
    s_observer = demo::kObserver;
    const size_t parsed = parse_opensky_states(demo::kOpenSkyStatesJson, strlen(demo::kOpenSkyStatesJson),
                                               s_flights, app_cfg::kMaxFlights);
    s_flight_count = select_airborne_by_distance(s_flights, parsed, s_observer);
}

}  // namespace

/**
 * @brief Starts LVGL and the hardware, loads flights and shows the closest one.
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

    load_demo_flights();
    carousel_reset(s_carousel, s_flight_count, app_cfg::kCardIntervalMs, hal_get_tick_ms());

    s_card = flight_card_create(lv_screen_active());
    lv_obj_add_event_cb(s_card.root, on_card_tap, LV_EVENT_CLICKED, nullptr);  // tap anywhere on the card
    show_current();
    return true;
}

/**
 * @brief One pass of the main loop: timed card rotation, LVGL work, then a short sleep.
 *
 * Full contract in app.h.
 */
void app_loop() {
    if (carousel_update(s_carousel, hal_get_tick_ms())) {
        show_current();  // the current card's time is up
    }
    lv_timer_handler();  // LVGL redraws, reads the pointer and fires events (including taps) here
    // Sleeping through the HAL (not std::this_thread) is what lets the ESP32's Wi-Fi task run,
    // and what lets the fake clock advance in tests.
    hal_sleep_ms(app_cfg::kLoopSleepMs);
}
