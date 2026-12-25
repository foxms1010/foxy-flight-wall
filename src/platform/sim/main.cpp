// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file main.cpp
 * @brief Desktop simulator entry point. Only starts the app and runs its loop.
 *
 * Everything hardware-specific lives in hal_sim.cpp, and everything else in src/app/.
 */
#include <cstdio>  // snprintf

#include "platform/sim/sim_updater.h"
#include "app/address_book.h"
#include "app/app.h"
#include "app/demo_flights.h"
#include "app/settings.h"
#include "app/strings.h"
#include "platform/fake/fake_network_scanner.h"
#include "platform/sim/file_settings_store.h"
#include "platform/sim/platform_config.h"

namespace {

/** A second public place, so switching location can be tried. */
constexpr GeoPoint kMidtown{33.7838, -84.3831};

/**
 * @brief The made-up entries the simulator starts with: public places only.
 *
 * @return The book.
 */
AddressBook sim_book() {
    AddressBook book = book_empty();
    UserPrefs unused = prefs_defaults();
    LocationEntry place{};
    snprintf(place.name, sizeof(place.name), "%s", strings::kDemoLocationName);
    place.lat_deg = demo::kObserver.lat_deg;
    place.lon_deg = demo::kObserver.lon_deg;
    book_put_location(book, -1, place, unused);
    snprintf(place.name, sizeof(place.name), "%s", strings::kSimOtherLocationName);
    place.lat_deg = kMidtown.lat_deg;
    place.lon_deg = kMidtown.lon_deg;
    book_put_location(book, -1, place, unused);
    NetworkEntry network{};
    snprintf(network.name, sizeof(network.name), "%s", strings::kSimNetworkName);
    snprintf(network.location, sizeof(network.location), "%s", strings::kDemoLocationName);
    book_put_network(book, -1, network, unused);
    return book;
}

/** A pretend scan that "finds" two networks at once. */
class SimScanner : public FakeNetworkScanner {
public:
    void start_scan() override {
        FakeNetworkScanner::start_scan();
        finish({strings::kSimNetworkName, strings::kSimOtherNetworkName});
    }
};

}  // namespace

/**
 * @brief Starts the app, then runs its main loop until the window is closed.
 *
 * @return 1 if the app could not start (the HAL couldn't open the window or the mouse).
 *         Otherwise never returns: closing the window exits the process from inside LVGL's
 *         SDL driver.
 */
int main() {
    static FileSettingsStore store(platform_cfg::kSettingsFile);
    static FileSettingsStore book_store(platform_cfg::kBookFile);
    static const AddressBook seed = sim_book();
    static SimScanner scanner;
    app_use_settings(&store, &book_store, &seed);
    app_use_network_scanner(&scanner);
    static SimUpdater updater;
    app_use_firmware_updater(&updater);

    app_show_greeting(true);

    if (!app_setup()) {
        return 1;  // app.h: false means the HAL failed and nothing was built, so don't loop
    }

    while (true) {
        app_loop();
    }
}
