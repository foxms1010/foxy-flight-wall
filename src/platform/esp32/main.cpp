// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief Entry point for the ESP32 boards: wires live OpenSky data into the app, then runs its loop.
 *
 * There is no main() here: on the ESP32, the Arduino core owns the real entry point. It
 * calls setup() once, then loop() forever. This file is the only one that reads secrets.h; the
 * values travel to src/app/ as plain config structs. Everything hardware-specific lives in the
 * other files of this folder, and everything else in src/app/.
 */
#include <Arduino.h>  // Serial, delay()

#include <cstdio>  // snprintf

#include "app/address_book.h"
#include "app/adsbdb_client.h"
#include "app/app.h"
#include "app/demo_flights.h"
#include "app/settings.h"
#include "app/flight_enricher.h"
#include "app/opensky_fetcher.h"
#include "app/route_cache.h"
#include "app/strings.h"
#include "platform/esp32/background_flight_source.h"
#include "platform/esp32/esp32_http_client.h"
#if FLIGHTWALL_OTA
#include "platform/esp32/esp32_firmware_updater.h"
#endif
#include "platform/esp32/nvs_settings_store.h"
#include "platform/esp32/esp32_config.h"

// secrets.h is gitignored, so a fresh clone doesn't have it. Fail the build with instructions
// instead of a confusing "file not found".
#if !__has_include("platform/esp32/secrets.h")
#error "Create src/platform/esp32/secrets.h: copy secrets.example.h next to it and fill in your values."
#endif
#include "platform/esp32/secrets.h"

namespace {

/** Retry interval while halted after a failed start, in milliseconds. */
constexpr uint32_t kHaltDelayMs = 1000;

NvsSettingsStore s_prefs_store(platform_cfg::kNvsKey);
NvsSettingsStore s_book_store(platform_cfg::kNvsBookKey);
AddressBook s_seed = book_empty();  // filled from secrets.h by fill_seed()

// Static storage on purpose: these hold tens of KB of buffers (too big for the loop task's
// stack), and they must outlive setup(). Declaration order is construction order.
Esp32HttpClient s_http;
OpenSkyFetcher s_fetcher(s_http, OpenSkyConfig{secrets::kOpenSkyClientId, secrets::kOpenSkyClientSecret,
                                              GeoPoint{secrets::kLocations[0].lat, secrets::kLocations[0].lon},
                                              app_cfg::kSearchRadiusKm});
VrsClient s_vrs(s_http);        // route files
AdsbdbClient s_adsbdb(s_http);  // same HTTPS client: only the fetch task uses it, one request at a time
RouteCache s_route_cache(app_cfg::kRouteCacheTtlMs);
AirlineCache s_airline_cache(app_cfg::kRouteCacheTtlMs);
AircraftCache s_aircraft_cache(app_cfg::kRouteCacheTtlMs);
FlightEnricher s_enricher(s_vrs, s_adsbdb, s_route_cache, s_airline_cache, s_aircraft_cache, app_cfg::kLookupsPerRefresh,
                          GeoPoint{secrets::kLocations[0].lat, secrets::kLocations[0].lon});
// On the heap, not static: it holds a whole flight list, and static RAM (about 124 KB here) is
// nearly full while the heap has room. Made once in setup() and never freed.
BackgroundFlightSource* s_source = nullptr;

/**
 * @brief Prints a message to the serial monitor and stops, for startup failures.
 *
 * A microcontroller has nowhere to return an exit code to, so halting with a message is the
 * equivalent of the simulator's `return 1`.
 *
 * @param message  What went wrong.
 */
[[noreturn]] void halt(const char* message) {
    Serial.println(message);
    while (true) {
        delay(kHaltDelayMs);  // delay() (not an empty loop) keeps the watchdog and other tasks happy
    }
}

/**
 * @brief Adds one location from secrets.h to the preloaded entries.
 */
void seed_location(const char* name, double lat, double lon) {
    UserPrefs unused = prefs_defaults();
    LocationEntry entry{};
    snprintf(entry.name, sizeof(entry.name), "%s", name);
    entry.lat_deg = lat;
    entry.lon_deg = lon;
    if (book_put_location(s_seed, -1, entry, unused) != BookError::kOk) {
        Serial.println("Settings: a location in secrets.h was skipped (duplicate name or bad value)");
    }
}

/**
 * @brief Adds one network from secrets.h to the preloaded entries.
 */
void seed_network(const char* name, const char* password, const char* location) {
    UserPrefs unused = prefs_defaults();
    NetworkEntry entry{};
    snprintf(entry.name, sizeof(entry.name), "%s", name);
    snprintf(entry.password, sizeof(entry.password), "%s", password);
    snprintf(entry.location, sizeof(entry.location), "%s", location);
    if (book_put_network(s_seed, -1, entry, unused) != BookError::kOk) {
        Serial.println("Settings: a network in secrets.h was skipped (duplicate name or short password)");
    }
}

/**
 * @brief Builds the entries the settings screens start with, until one is edited on screen.
 */
void fill_seed() {
    for (const secrets::Location& location : secrets::kLocations) {
        seed_location(location.name, location.lat, location.lon);
    }
    seed_location(strings::kDemoLocationName, demo::kObserver.lat_deg, demo::kObserver.lon_deg);  // public place
    for (const secrets::Network& network : secrets::kNetworks) {
        seed_network(network.ssid, network.password, network.location);
    }
}

}  // namespace

/**
 * @brief Called once by the Arduino core after boot: opens the serial port, sets up live flight
 *        data and starts the app.
 */
void setup() {
    Serial.begin(platform_cfg::kSerialBaud);

    fill_seed();
    app_use_settings(&s_prefs_store, &s_book_store, &s_seed);
    s_source = new BackgroundFlightSource(s_fetcher, s_enricher, s_http);
    if (!s_source->start()) {
        halt("Could not start the fetch task (out of memory)");
    }
    app_use_flight_source(s_source);  // the app asks for its first flights during app_setup()
    app_use_network_scanner(s_source);  // only after s_source exists
#if FLIGHTWALL_OTA
    static Esp32FirmwareUpdater updater;
    app_use_firmware_updater(&updater);  // boards with two program slots only
#endif

    // Christmas message while Wi-Fi and the first flights come in, worded privately.
    app_show_greeting(true, GreetingText{secrets::kGreetingTitle, secrets::kGreetingFrom});
    app_set_home_label(secrets::kSantaHomeLabel);  // Santa's destination, named privately

    if (!app_setup()) {
        // app.h: false means the HAL failed and nothing was built, so loop() must not run app_loop().
        halt("app_setup() failed: display or touch did not start");
    }
}

/**
 * @brief Called over and over by the Arduino core after setup(): runs one pass of the app.
 */
void loop() {
    app_loop();
#if FLIGHTWALL_OTA
    Esp32FirmwareUpdater::confirm_when_healthy();
#endif
}
