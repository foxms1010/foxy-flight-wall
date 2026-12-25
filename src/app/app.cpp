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

#include <cstring>  // strcmp, strncpy, memcmp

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
#include "app/settings.h"
#include "app/settings_screen.h"
#include "app/strings.h"

namespace {

/** Milliseconds in a second. */
constexpr uint32_t kMsPerSecond = 1000;

FlightSource* s_override = nullptr;  ///< Source chosen with app_use_flight_source(), if any.
DemoFlightSource s_demo;             ///< Built-in source, used when there is no override.
FlightSource* s_source = nullptr;    ///< Source in use since app_setup().

SettingsStore* s_store = nullptr;        ///< Where the choices are saved, if anywhere.
SettingsStore* s_book_store = nullptr;   ///< Where edited entries are saved, if anywhere.
const AddressBook* s_seed = nullptr;     ///< Preloaded entries from app_use_settings().
NetworkScanner* s_scanner = nullptr;     ///< For "Add a network".
AddressBook s_book{};                    ///< Saved networks and locations in use.
BookView s_view{};                       ///< s_book as lists.
bool s_book_changed = false;             ///< Set by the settings screens.
UserPrefs s_prefs{};                     ///< The viewer's choices, edited by the settings screens.
UserPrefs s_saved_prefs{};               ///< The choices as last applied, to spot changes.
SearchSettings s_search{};               ///< What the source was last told.
int s_connected = -1;                    ///< Last network the source reported.
LinkState s_link = LinkState::kUp;       ///< Last connection state the source reported.

/** How asking for the current area's flights has gone. */
enum class Fetch { kWaiting, kOk, kFailed };
Fetch s_fetch = Fetch::kWaiting;         ///< Result of the latest finished refresh.

Flight s_flights[app_cfg::kMaxFlights];  ///< Airborne flights, closest first. Fixed block, no heap.
size_t s_flight_count = 0;               ///< Valid entries in s_flights.
GeoPoint s_observer_setting = demo::kObserver;  ///< Viewer position chosen with app_set_observer().
GeoPoint s_observer{};                   ///< Where distances are measured from, fixed at app_setup().
const char* s_location_name = strings::kDemoLocationName;  ///< Set with app_set_location_name().
Carousel s_carousel{};                   ///< Which flight is showing, and since when.
IntervalTimer s_poll_timer{};            ///< When to ask the source for fresh data.
FlightCardHandles s_card{};              ///< The on-screen card.

/** @return Why there are no flights to show: only a successful fetch means an empty sky. */
const char* empty_message() {
    if (s_link == LinkState::kConnecting) {
        return strings::kConnecting;
    }
    if (s_link == LinkState::kDown) {
        return strings::kNoWifi;
    }
    if (s_fetch == Fetch::kFailed) {
        return strings::kNoData;
    }
    return s_fetch == Fetch::kWaiting ? strings::kLooking : strings::kNoFlights;
}

/** @return What to warn about while old flights are on screen, or "". */
const char* stale_warning() {
    if (s_link == LinkState::kDown) {
        return strings::kOffline;
    }
    return s_fetch == Fetch::kFailed ? strings::kNotUpdating : "";
}

/**
 * @brief Puts the carousel's current flight on the card, or the message saying why there is none.
 */
void show_current() {
    flight_card_set_warning(s_card, stale_warning());
    if (s_flight_count == 0) {
        flight_card_show_empty(s_card, empty_message());
        return;
    }
    const Flight& flight = s_flights[s_carousel.index];
    const GeoPoint where = flight_position(flight);
    flight_card_show(s_card, flight, geo::distance_km(s_observer, where), geo::bearing_deg(s_observer, where),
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
 * @brief Works out where to search from the choices, shows the location's name, and tells the
 *        source if anything differs from what it was last told.
 *
 * @param force  Tell the source even if nothing changed.
 * @return True if the place or radius changed, so the flights on screen are for the wrong area.
 */
bool update_search(bool force) {
    const SavedLocation& where = s_view.lists.locations[active_location(s_view.lists, s_prefs, s_connected)];
    const SearchSettings next{where.position, static_cast<double>(s_prefs.radius_km),
                              network_index(s_view.lists, s_prefs)};
    const bool moved = next.observer.lat_deg != s_search.observer.lat_deg ||
                       next.observer.lon_deg != s_search.observer.lon_deg || next.radius_km != s_search.radius_km;
    const bool changed = moved || next.network != s_search.network;
    s_search = next;
    s_observer = next.observer;
    flight_card_set_location(s_card, where.name);
    if (changed || force) {
        s_source->configure(s_search);
    }
    return moved;
}

/**
 * @brief Empties the list and asks for flights in the new area.
 */
void restart_flights() {
    s_flight_count = 0;
    s_fetch = Fetch::kWaiting;  // the old result was for the old area or networks
    carousel_reset(s_carousel, 0, s_carousel.interval_ms, hal_get_tick_ms());
    show_current();
    s_source->request_refresh();
}

void apply_source_result();

/**
 * @brief Applies and saves what was changed on the settings screens.
 */
void on_settings_closed() {
    if (!s_book_changed && memcmp(&s_prefs, &s_saved_prefs, sizeof(s_prefs)) == 0) {
        return;
    }
    s_saved_prefs = s_prefs;
    if (s_store != nullptr) {
        prefs_save(*s_store, s_prefs);
    }
    s_carousel.interval_ms = static_cast<uint32_t>(s_prefs.card_seconds) * kMsPerSecond;
    flight_card_set_units(s_card, s_prefs.miles);

    apply_source_result();  // collect any finished result first, so it can't arrive afterwards
    if (s_book_changed) {
        s_book_changed = false;
        if (s_book_store != nullptr) {
            if (s_seed != nullptr && memcmp(&s_book, s_seed, sizeof(s_book)) == 0) {
                book_forget(*s_book_store);  // back to the preloaded entries, and follow them again
            } else {
                book_save(*s_book_store, s_book);
            }
        }
        book_view(s_book, &s_view);
        s_source->set_networks(s_book.networks, s_book.network_count);
        s_connected = -1;  // positions in the list may have moved
        update_search(true);
        restart_flights();
        return;
    }
    const int network_before = s_search.network;
    if (update_search(false)) {
        restart_flights();
        return;
    }
    if (s_search.network != network_before) {
        s_source->request_refresh();
    }
    show_current();  // redraw in the new units
}

/** Shows a brightness while it is being chosen. */
void on_brightness(uint8_t percent) { hal_set_brightness(percent); }

/** Gear tap: opens the settings screens. */
void on_gear_tap(lv_event_t* /*e*/) {
    settings_screen_open(SettingsContext{&s_book, &s_prefs, &s_book_changed, s_scanner, on_brightness,
                                         on_settings_closed, s_seed, s_source});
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
    const FetchStatus status = s_source->poll(s_flights, app_cfg::kMaxFlights, &received);
    if (status == FetchStatus::kNothingNew) {
        return;
    }
    if (status == FetchStatus::kFailed) {  // keep the old list on screen, and say it is old
        s_fetch = Fetch::kFailed;
        show_current();
        return;
    }
    s_fetch = Fetch::kOk;

    s_flight_count = select_airborne_by_distance(s_flights, received, s_observer);
    if (had_flights && s_flight_count > 0) {
        // Same aircraft stays on screen and keeps its remaining time.
        carousel_replace(s_carousel, s_flight_count, index_of_aircraft(current));
    } else {
        // Nothing was showing before (or nothing is now): start fresh with a full interval.
        carousel_reset(s_carousel, s_flight_count, s_carousel.interval_ms, hal_get_tick_ms());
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
 * @brief Chooses the location name. See app.h.
 */
void app_set_location_name(const char* name) {
    s_location_name = name;
}

/**
 * @brief Chooses the flight source. See app.h.
 */
void app_use_flight_source(FlightSource* source) {
    s_override = source;
}

/**
 * @brief Chooses storage and saved lists. See app.h.
 */
void app_use_settings(SettingsStore* prefs_store, SettingsStore* book_store, const AddressBook* seed) {
    s_store = prefs_store;
    s_book_store = book_store;
    s_seed = seed;
}

/**
 * @brief Chooses the network scanner. See app.h.
 */
void app_use_network_scanner(NetworkScanner* scanner) { s_scanner = scanner; }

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
    if (s_book_store == nullptr || !book_load(*s_book_store, &s_book)) {
        if (s_seed != nullptr) {
            memcpy(&s_book, s_seed, sizeof(s_book));  // byte for byte, so the two compare equal
        } else {
            s_book = book_empty();
        }
    }
    if (s_book.location_count == 0) {  // no saved or preloaded location: the demo viewer unless set
        LocationEntry here{};
        strncpy(here.name, s_location_name, sizeof(here.name) - 1);
        here.lat_deg = s_observer_setting.lat_deg;
        here.lon_deg = s_observer_setting.lon_deg;
        s_book.locations[0] = here;
        s_book.location_count = 1;
    }
    book_view(s_book, &s_view);
    s_book_changed = false;
    s_prefs = (s_store != nullptr) ? prefs_load(*s_store) : prefs_defaults();
    s_saved_prefs = s_prefs;
    hal_set_brightness(s_prefs.brightness_pct);
    s_flight_count = 0;
    s_connected = -1;
    s_link = s_source->link_state();
    s_fetch = Fetch::kWaiting;
    s_search = SearchSettings{};
    const uint32_t now = hal_get_tick_ms();
    carousel_reset(s_carousel, 0, static_cast<uint32_t>(s_prefs.card_seconds) * kMsPerSecond, now);
    interval_timer_reset(s_poll_timer, app_cfg::kPollIntervalMs, now);
    settings_screen_reset();

    s_card = flight_card_create(lv_screen_active());
    // Tap anywhere on the card to skip. The gear is its own target, so it doesn't skip.
    lv_obj_add_event_cb(s_card.root, on_card_tap, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(s_card.gear, on_gear_tap, LV_EVENT_CLICKED, nullptr);
    flight_card_set_units(s_card, s_prefs.miles);
    s_source->set_networks(s_book.networks, s_book.network_count);
    update_search(true);  // tell the source where to look before asking it for anything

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

    const int connected = s_source->connected_network();
    if (connected != s_connected) {  // with Match Wi-Fi the location follows the network
        s_connected = connected;
        if (update_search(false)) {
            restart_flights();
        }
    }

    const LinkState link = s_source->link_state();
    if (link != s_link) {
        s_link = link;
        show_current();
    }

    if (carousel_update(s_carousel, now)) {
        show_current();  // the current card's time is up
    }
    lv_timer_handler();  // LVGL redraws, reads the pointer and fires events (including taps) here
    // Sleeping through the HAL (not std::this_thread) is what lets the ESP32's Wi-Fi task run,
    // and what lets the fake clock advance in tests.
    hal_sleep_ms(app_cfg::kLoopSleepMs);
}
