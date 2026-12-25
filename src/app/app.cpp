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
#include "app/greeting.h"
#include "app/hal.h"
#include "app/interval_timer.h"
#include "app/local_time.h"
#include "app/quiet_hours.h"
#include "app/santa.h"
#include "app/theme.h"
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
FirmwareUpdater* s_updater = nullptr;    ///< For "Update", or nullptr.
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

bool s_want_greeting = false;            ///< Set with app_show_greeting().
GreetingText s_greeting_text = kDefaultGreetingText;  ///< Likewise.
GreetingHandles s_greeting{};            ///< The greeting; .screen is nullptr when not showing.
lv_obj_t* s_card_screen = nullptr;       ///< Screen to return to after the greeting or sleep.
lv_obj_t* s_card_home = nullptr;         ///< The screen the flight card is on.
bool s_greeting_tapped = false;          ///< Set by a tap, acted on by the loop.
uint32_t s_greeting_start = 0;           ///< When the greeting appeared.
uint32_t s_greeting_frame = 0;           ///< When it was last animated.

const char* s_home_label = strings::kSantaHome;  ///< Set with app_set_home_label().
SantaStatus s_santa{};                   ///< Where the sleigh is; leg is kNone outside Christmas.
int s_santa_minute = -1;                 ///< So its numbers refresh once a minute.
size_t s_santa_slot = 0;                 ///< Santa's place among the cards, never first; 0 is unpicked.
uint32_t s_random = 0;                   ///< Shuffled for each new place.

/** Whether the screen is on, and if not, why. */
enum class Sleep { kAwake, kByButton, kByQuietHours };
Sleep s_sleep = Sleep::kAwake;           ///< Current state.
lv_obj_t* s_sleep_screen = nullptr;      ///< Blank screen that swallows the waking tap.
bool s_wake_tapped = false;              ///< Set by that tap, acted on by the loop.
bool s_moon_tapped = false;              ///< Likewise for the moon button.

/** @return 1 while Santa has a card. He waits for a real flight, so he is never the first. */
size_t santa_slots() { return s_santa.leg != SantaLeg::kNone && s_flight_count > 0 ? 1 : 0; }

/** @return Number of cards in the rotation. */
size_t card_count() { return s_flight_count + santa_slots(); }

/** @return Whether card @p index is Santa's. */
bool is_santa_card(size_t index) { return santa_slots() == 1 && index == s_santa_slot; }

/** @return The place in s_flights of card @p index, which is not Santa's. */
size_t flight_of_card(size_t index) { return index - (santa_slots() == 1 && index > s_santa_slot ? 1 : 0); }

/** @return The card showing the flight at @p flight in s_flights. */
size_t card_of_flight(size_t flight) { return flight + (santa_slots() == 1 && flight >= s_santa_slot ? 1 : 0); }

/** @brief Picks a random place for Santa, after at least one real flight. */
void pick_santa_slot() {
    // A linear congruential step, stirred with the clock, which network timing makes uneven.
    s_random = s_random * 1664525u + 1013904223u + hal_get_tick_ms();
    s_santa_slot = santa_slots() == 1 ? 1 + (s_random >> 16) % s_flight_count : 0;
}

/** @brief Picks a place only if Santa has none that still exists. */
void keep_santa_slot() {
    if (santa_slots() == 0 || s_santa_slot == 0 || s_santa_slot > s_flight_count) {
        pick_santa_slot();
    }
}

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
    if (is_santa_card(s_carousel.index)) {
        flight_card_show_santa(s_card, s_santa, s_home_label, s_carousel.index, card_count());
        return;
    }
    if (s_flight_count == 0) {
        flight_card_show_empty(s_card, empty_message());
        return;
    }
    const size_t i = flight_of_card(s_carousel.index);
    const Flight& flight = s_flights[i];
    const GeoPoint where = flight_position(flight);
    flight_card_show(s_card, flight, geo::distance_km(s_observer, where), geo::bearing_deg(s_observer, where),
                     s_carousel.index, card_count());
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
        if (s_carousel.index == 0) {
            pick_santa_slot();
        }
        show_current();
    }
}

/** Tap on the greeting: only noted here, so the screen isn't deleted inside its own event. */
void on_greeting_tap(lv_event_t* /*e*/) { s_greeting_tapped = true; }

/** Opens the greeting over the flight card. */
void open_greeting(uint32_t now) {
    s_card_screen = lv_screen_active();
    s_greeting = greeting_create(s_greeting_text);
    lv_obj_add_event_cb(s_greeting.screen, on_greeting_tap, LV_EVENT_CLICKED, nullptr);
    lv_screen_load(s_greeting.screen);
    s_greeting_tapped = false;
    s_greeting_start = now;
    s_greeting_frame = now;
}

/**
 * @brief Animates the greeting, and swaps to the flight card when its time is up.
 *
 * @param now  Current tick.
 */
void update_greeting(uint32_t now) {
    if (s_greeting.screen == nullptr) {
        return;
    }
    const uint32_t elapsed = now - s_greeting_start;
    if (s_greeting_tapped || greeting_done(elapsed, s_fetch != Fetch::kWaiting)) {
        lv_screen_load(s_card_screen);
        lv_obj_delete(s_greeting.screen);
        s_greeting = GreetingHandles{};
        carousel_reset(s_carousel, card_count(), s_carousel.interval_ms, now);  // first card gets its full time
        show_current();
    } else if (now - s_greeting_frame >= greeting_cfg::kFrameMs) {
        s_greeting_frame = now;
        greeting_animate(s_greeting, elapsed);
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
    carousel_reset(s_carousel, card_count(), s_carousel.interval_ms, hal_get_tick_ms());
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
                                         on_settings_closed, s_seed, s_source, s_updater});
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
    const bool on_santa = is_santa_card(s_carousel.index);
    if (had_flights && !on_santa) {
        strncpy(current, s_flights[flight_of_card(s_carousel.index)].icao24, sizeof(current) - 1);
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
    keep_santa_slot();  // the number of flights may have changed
    if (on_santa) {
        carousel_replace(s_carousel, card_count(), s_santa_slot);
    } else if (had_flights && s_flight_count > 0) {
        // Same aircraft stays on screen and keeps its remaining time.
        carousel_replace(s_carousel, card_count(), card_of_flight(index_of_aircraft(current)));
    } else {
        // Nothing was showing before (or nothing is now): start fresh with a full interval.
        carousel_reset(s_carousel, card_count(), s_carousel.interval_ms, hal_get_tick_ms());
    }
    show_current();
}

/**
 * @brief Keeps Santa's card up to date with the calendar.
 *
 * @param now  Current tick.
 */
void update_santa(uint32_t now) {
    uint32_t utc = 0;
    SantaStatus next{};
    int minute = -1;
    if (hal_get_utc_time(&utc)) {
        next = santa_status(eastern_time(utc), s_observer);
        minute = static_cast<int>(utc / 60);
    }
    if (next.leg != s_santa.leg) {  // he joins or leaves; keep the same flight on screen
        const bool had_flight = s_flight_count > 0 && !is_santa_card(s_carousel.index);
        const size_t flight = had_flight ? flight_of_card(s_carousel.index) : 0;
        s_santa = next;
        keep_santa_slot();
        carousel_replace(s_carousel, card_count(), card_of_flight(flight));
        s_santa_minute = minute;
        show_current();
        return;
    }
    s_santa = next;
    if (is_santa_card(s_carousel.index) && minute != s_santa_minute) {
        s_santa_minute = minute;
        show_current();  // its numbers have moved on
    }
}

/** A tap on the dark screen. */
void on_wake_tap(lv_event_t* /*e*/) { s_wake_tapped = true; }

/** The moon button. */
void on_moon_tap(lv_event_t* /*e*/) { s_moon_tapped = true; }

/**
 * @brief Turns the screen off, behind a blank screen so the waking tap presses nothing.
 *
 * @param why  Button or quiet hours.
 */
void go_to_sleep(Sleep why) {
    s_sleep = why;
    s_card_screen = lv_screen_active();
    s_sleep_screen = lv_obj_create(nullptr);
    lv_obj_remove_style_all(s_sleep_screen);
    lv_obj_set_style_bg_color(s_sleep_screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_sleep_screen, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(s_sleep_screen, on_wake_tap, LV_EVENT_CLICKED, nullptr);
    lv_screen_load(s_sleep_screen);
    s_wake_tapped = false;
    hal_set_brightness(0);
}

/** Turns the screen back on and asks for fresh flights. */
void wake_up() {
    s_sleep = Sleep::kAwake;
    lv_screen_load(s_card_screen);
    lv_obj_delete(s_sleep_screen);
    s_sleep_screen = nullptr;
    lv_display_trigger_activity(nullptr);  // starts the minute before quiet hours apply again
    hal_set_brightness(s_prefs.brightness_pct);
    s_source->request_refresh();
    show_current();
}

/** @brief Decides whether the screen should change between off and on. */
void update_sleep() {
    uint32_t utc = 0;
    bool quiet_now = false;
    if (hal_get_utc_time(&utc)) {
        const LocalTime now = eastern_time(utc);
        quiet_now = quiet::contains(s_prefs.screen_off_minute, s_prefs.screen_on_minute, now.hour * 60 + now.minute);
    }
    if (s_sleep != Sleep::kAwake) {
        if (s_wake_tapped || (s_sleep == Sleep::kByQuietHours && !quiet_now)) {
            wake_up();
        }
        return;
    }
    const bool on_card = s_greeting.screen == nullptr && lv_screen_active() == s_card_home;
    if (on_card && s_moon_tapped) {
        go_to_sleep(Sleep::kByButton);
    } else if (on_card && quiet_now && lv_display_get_inactive_time(nullptr) >= app_cfg::kQuietAwakeMs) {
        go_to_sleep(Sleep::kByQuietHours);
    }
    s_moon_tapped = false;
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

/** See app.h. */
void app_use_firmware_updater(FirmwareUpdater* updater) { s_updater = updater; }

/** See app.h. */
void app_set_home_label(const char* label) { s_home_label = label; }

/** See app.h. */
void app_show_greeting(bool show, const GreetingText& text) {
    s_want_greeting = show;
    s_greeting_text = text;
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

    s_card_home = lv_screen_active();
    s_card = flight_card_create(s_card_home);
    lv_obj_add_event_cb(s_card.moon, on_moon_tap, LV_EVENT_CLICKED, nullptr);
    s_santa = SantaStatus{};
    s_santa_slot = 0;
    s_sleep = Sleep::kAwake;
    s_sleep_screen = nullptr;
    s_moon_tapped = false;
    // Tap anywhere on the card to skip. The gear is its own target, so it doesn't skip.
    lv_obj_add_event_cb(s_card.root, on_card_tap, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(s_card.gear, on_gear_tap, LV_EVENT_CLICKED, nullptr);
    flight_card_set_units(s_card, s_prefs.miles);
    s_source->set_networks(s_book.networks, s_book.network_count);
    update_search(true);  // tell the source where to look before asking it for anything

    s_source->request_refresh();  // first data now; later refreshes follow the poll timer
    apply_source_result();        // instant for the demo source; a live one reports kNothingNew yet
    show_current();               // draws the "no flights" state if nothing has arrived

    s_greeting = GreetingHandles{};  // any earlier one went with lv_deinit()
    if (s_want_greeting) {
        open_greeting(now);
    }
    return true;
}

/**
 * @brief One pass of the main loop: data refresh, card rotation, LVGL work, then a short sleep.
 *
 * Full contract in app.h.
 */
void app_loop() {
    const uint32_t now = hal_get_tick_ms();
    if (interval_timer_due(s_poll_timer, now) && s_sleep == Sleep::kAwake && !settings_screen_is_updating()) {  // no lookups while off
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
        if (s_carousel.index == 0) {
            pick_santa_slot();  // somewhere new each lap
        }
        show_current();  // the current card's time is up
    }
    update_greeting(now);
    update_santa(now);
    update_sleep();
    lv_timer_handler();  // LVGL redraws, reads the pointer and fires events (including taps) here
    // Sleeping through the HAL (not std::this_thread) is what lets the ESP32's Wi-Fi task run,
    // and what lets the fake clock advance in tests.
    hal_sleep_ms(app_cfg::kLoopSleepMs);
}
