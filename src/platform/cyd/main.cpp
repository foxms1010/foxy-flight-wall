// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief CYD entry point: wires live OpenSky data into the app, then runs its loop.
 *
 * There is no main() here: on the ESP32, the Arduino core owns the real entry point. It
 * calls setup() once, then loop() forever. This file is the only one that reads secrets.h; the
 * values travel to src/app/ as plain config structs. Everything hardware-specific lives in the
 * other files of this folder, and everything else in src/app/.
 */
#include <Arduino.h>  // Serial, delay()

#include "app/adsbdb_client.h"
#include "app/app.h"
#include "app/flight_enricher.h"
#include "app/opensky_fetcher.h"
#include "app/route_cache.h"
#include "platform/cyd/background_flight_source.h"
#include "platform/cyd/cyd_http_client.h"
#include "platform/cyd/platform_config.h"

// secrets.h is gitignored, so a fresh clone doesn't have it. Fail the build with instructions
// instead of a confusing "file not found".
#if !__has_include("platform/cyd/secrets.h")
#error "Create src/platform/cyd/secrets.h: copy secrets.example.h next to it and fill in your values."
#endif
#include "platform/cyd/secrets.h"

namespace {

/** Retry interval while halted after a failed start, in milliseconds. */
constexpr uint32_t kHaltDelayMs = 1000;

// Static storage on purpose: these hold tens of KB of buffers (too big for the loop task's
// stack), and they must outlive setup(). Declaration order is construction order.
CydHttpClient s_http(secrets::kWifiSsid, secrets::kWifiPassword);
OpenSkyFetcher s_fetcher(s_http, OpenSkyConfig{secrets::kOpenSkyClientId, secrets::kOpenSkyClientSecret,
                                              GeoPoint{secrets::kObserverLatDeg, secrets::kObserverLonDeg},
                                              app_cfg::kSearchRadiusKm});
AdsbdbClient s_adsbdb(s_http);  // same HTTPS client: only the fetch task uses it, one request at a time
RouteCache s_route_cache(app_cfg::kRouteCacheTtlMs);
AircraftCache s_aircraft_cache(app_cfg::kRouteCacheTtlMs);
FlightEnricher s_enricher(s_adsbdb, s_route_cache, s_aircraft_cache, app_cfg::kLookupsPerRefresh,
                          GeoPoint{secrets::kObserverLatDeg, secrets::kObserverLonDeg});
BackgroundFlightSource s_source(s_fetcher, s_enricher);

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

}  // namespace

/**
 * @brief Called once by the Arduino core after boot: opens the serial port, sets up live flight
 *        data and starts the app.
 */
void setup() {
    Serial.begin(platform_cfg::kSerialBaud);

    app_set_observer(GeoPoint{secrets::kObserverLatDeg, secrets::kObserverLonDeg});
    if (!s_source.start()) {
        halt("Could not start the fetch task (out of memory)");
    }
    app_use_flight_source(&s_source);  // the app asks for its first flights during app_setup()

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
}
