// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file app.h
 * @brief The app's entry points. Every platform's main() or setup()/loop() calls only these.
 */
#pragma once

#include "app/firmware_updater.h"
#include "app/greeting.h"

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/geo.h"  // GeoPoint
#include "app/address_book.h"  // AddressBook, SettingsStore
#include "app/network_scanner.h"

class FlightSource;  // defined in flight_source.h; callers that provide one include that header

/** App-wide settings: loop timing, card rotation, list size. */
namespace app_cfg {

/**
 * Milliseconds app_loop() sleeps after each pass. Short enough that touches feel instant;
 * long enough that the CPU (and on the ESP32, the Wi-Fi task) gets time to itself.
 */
constexpr uint32_t kLoopSleepMs = 5;

/**
 * How long each flight card stays up before the next one, in ms. A tap skips ahead sooner.
 * Separate from how often flight data is fetched (kPollIntervalMs).
 */
constexpr uint32_t kCardIntervalMs = 3000;

/**
 * How often the app asks the flight source for fresh data, in ms. Independent of the card
 * interval above. Live sources have rate limits (OpenSky counts requests), so keep this
 * generous.
 */
constexpr uint32_t kPollIntervalMs = 30000;

/**
 * How far from the viewer to look for aircraft, in km. OpenSky charges API credits by the
 * size of the search area; a radius this size stays in the cheapest tier (under 25 square
 * degrees) at any latitude the app is likely to run.
 */
constexpr double kSearchRadiusKm = settings_cfg::kDefaultRadiusKm;

/**
 * How many new routes, and separately how many new aircraft, one refresh may look up on adsbdb. The first lookup of a batch pays
 * a slow TLS handshake (about 12 s on the CYD), but the rest reuse its connection and take
 * about 0.2 s each, so this can be generous. It runs after the cards are shown, so a bigger
 * number delays routes, not the display. A busy sky still fills in over several refreshes.
 */
constexpr size_t kLookupsPerRefresh = 6;

/**
 * How long a looked-up route (or "unknown") is remembered, in ms: 6 hours. Airlines reuse a
 * callsign for different routes on different days, so it shouldn't be remembered forever.
 */
constexpr uint32_t kRouteCacheTtlMs = 6u * 60u * 60u * 1000u;

/**
 * Most aircraft the app keeps at once. Each Flight is about 230 bytes (route and aircraft text included),
 * and two lists of this size live in static RAM, which is limited to about 125 KB on the CYD,
 * so keep this modest. A 30 km radius rarely holds more; extra aircraft are ignored.
 */
constexpr size_t kMaxFlights = 64;


constexpr uint32_t kQuietAwakeMs = 60000;  ///< In quiet hours, off after this long untouched.

}  // namespace app_cfg

/**
 * @brief Sets where the viewer is: distances are measured from here and the closest aircraft
 *        comes first. Call before app_setup().
 *
 * Without this call the app uses the demo viewer position (Atlanta airport), which matches
 * the built-in demo flights.
 *
 * @param observer  The viewer's position.
 */
void app_set_observer(GeoPoint observer);

/**
 * @brief Sets the name of the place being watched from, shown on the card. Call before
 *        app_setup().
 *
 * Without this call the card shows the demo location's name, matching the demo viewer.
 *
 * @param name  Plain ASCII text. Must stay alive for as long as the app runs.
 */
void app_set_location_name(const char* name);

/**
 * @brief Chooses where flights come from. Call before app_setup().
 *
 * Without this call the app uses the built-in demo data. A platform with live data, or a test
 * with a scripted source, passes its own.
 *
 * @param source  Source to use. Must stay alive for as long as the app runs. nullptr goes back
 *                to the demo data.
 */
void app_use_flight_source(FlightSource* source);

/**
 * @brief Gives the app somewhere to keep settings, and the entries to start with. Call before
 *        app_setup().
 *
 * The seed is used until an entry is changed on screen; from then on the saved book is used.
 * Without a seed the only location is the one from app_set_observer() and
 * app_set_location_name().
 *
 * @param prefs_store  Where the choices are kept, or nullptr. Must outlive the app.
 * @param book_store   Where edited entries are kept, or nullptr. Must outlive the app.
 * @param seed         Preloaded networks and locations, or nullptr. Must outlive the app.
 */
void app_use_settings(SettingsStore* prefs_store, SettingsStore* book_store, const AddressBook* seed);

/**
 * @brief Chooses how "Add a network" finds networks. Call before app_setup().
 *
 * @param scanner  Scanner, or nullptr to only type names. Must outlive the app.
 */
void app_use_network_scanner(NetworkScanner* scanner);

/**
 * @brief Lets settings offer "Update" over Wi-Fi. Call before app_setup().
 *
 * @param updater  Updater, or nullptr on a board that cannot. Must outlive the app.
 */
void app_use_firmware_updater(FirmwareUpdater* updater);

/**
 * @brief Chooses whether to open on the Christmas greeting (greeting.h). Call before app_setup().
 *
 * It gives way to the flights once they have arrived and it has been readable for a while, or
 * at a tap.
 *
 * @param show  True to show it.
 * @param text  What it says; its strings must stay alive for as long as the app runs.
 */
void app_show_greeting(bool show, const GreetingText& text = kDefaultGreetingText);

/**
 * @brief What to call the viewer's place on Santa's card. Call before app_setup().
 *
 * @param label  Plain ASCII; must stay alive for as long as the app runs.
 */
void app_set_home_label(const char* label);

/**
 * @brief Starts LVGL, brings up the display and input through the HAL, and builds the UI.
 *
 * Asks the flight source for a first list, keeps the aircraft in the air sorted closest-first,
 * and shows the closest one on a flight card. Refreshes the list every
 * app_cfg::kPollIntervalMs after that. Call once, before app_loop().
 *
 * @post On true: LVGL reads time from hal_get_tick_ms() and the first flight card (or the
 *       "no flights" message) is on the display.
 * @post On false: the HAL could not start the display or input. Nothing was built, and the
 *       caller must not call app_loop(). What happens next (exit, restart, show an error) is
 *       up to the platform's entry point.
 *
 * @return True if the app is ready to run, false if the hardware failed to start.
 */
bool app_setup();

/**
 * @brief Runs one pass of the main loop: asks the flight source for fresh data when it's time
 *        and applies any result, rotates the card if its time is up, lets LVGL redraw and
 *        handle input (a tap on the card shows the next one), then sleeps.
 *
 * Call repeatedly, forever, after app_setup() returned true.
 *
 * @pre app_setup() returned true.
 */
void app_loop();
