// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file settings.h
 * @brief The viewer's choices, the saved networks and locations they choose from, and the rules
 *        that decide which location is in use.
 *
 * Network passwords are not here: the app only needs names. The platform keeps the passwords,
 * in a list in the same order.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint8_t

#include "app/geo.h"
#include "app/settings_store.h"

/** Sizes, steps and defaults of the settings. */
namespace settings_cfg {

/** Room for a network or location name (a Wi-Fi name is at most 32 characters). */
constexpr size_t kNameSize = 32 + 1;

constexpr uint8_t kRadiusStepsKm[] = {5, 10, 15, 20, 25, 30, 35, 40, 45, 50};  ///< Search radius choices.
/** Radius choices when showing miles: 5 to 30 mi in steps of 5, held as the nearest whole km. */
constexpr uint8_t kRadiusStepsMilesAsKm[] = {8, 16, 24, 32, 40, 48};
constexpr uint8_t kCardSecondsSteps[] = {3, 5, 8, 10, 15, 30};  ///< Seconds per card choices.
constexpr uint8_t kBrightnessStepsPct[] = {20, 40, 60, 80, 100};  ///< Never dark enough to be lost.

constexpr uint8_t kDefaultRadiusKm = 48;      ///< Search radius on a new board: 30 miles.
constexpr bool kDefaultMiles = true;          ///< Distances in miles on a new board.
constexpr uint8_t kDefaultCardSeconds = 3;    ///< Seconds per card on a new board.
constexpr uint8_t kDefaultBrightnessPct = 100;  ///< Brightness on a new board.

/** Layout version of the saved block: change it when UserPrefs changes. */
constexpr uint8_t kPrefsVersion = 5;

}  // namespace settings_cfg

/** A saved Wi-Fi network, as the app knows it. */
struct NetworkInfo {
    const char* name;            ///< Network name.
    const char* usual_location;  ///< Name of the location it is used at, or nullptr.
};

/** A saved place to watch from. */
struct SavedLocation {
    const char* name;   ///< Shown on the card.
    GeoPoint position;  ///< Where it is.
};

/** Everything that can be picked from. The arrays must outlive the app. */
struct SavedLists {
    const NetworkInfo* networks;     ///< May be nullptr if network_count is 0.
    size_t network_count;            ///< Number of networks.
    const SavedLocation* locations;  ///< At least one.
    size_t location_count;           ///< Number of locations.
};

/** The viewer's choices. Plain data, saved as one block. */
struct UserPrefs {
    uint8_t version;                        ///< settings_cfg::kPrefsVersion.
    char network[settings_cfg::kNameSize];  ///< Chosen network; "" means Auto.
    char location[settings_cfg::kNameSize];  ///< Chosen location; "" means Match Wi-Fi.
    uint8_t radius_km;                      ///< Search radius.
    uint8_t card_seconds;                   ///< How long each card shows.
    uint8_t brightness_pct;                 ///< Screen brightness.
    bool miles;                             ///< Show distances in miles instead of km.
    uint16_t screen_off_minute;             ///< Nightly screen-off, minutes after midnight, or quiet::kNever.
    uint16_t screen_on_minute;              ///< When the screen comes back.
};

/** @return The settings of a new board. */
UserPrefs prefs_defaults();

/**
 * @brief Reads saved settings. Anything missing or out of range becomes the default.
 *
 * @param store  Where they were saved.
 * @return Settings that are safe to use.
 */
UserPrefs prefs_load(SettingsStore& store);

/**
 * @brief Saves settings.
 *
 * @param store  Where to keep them.
 * @param prefs  What to keep.
 */
void prefs_save(SettingsStore& store, const UserPrefs& prefs);

/**
 * @brief The next search radius up or down, stopping at the ends. With @p miles the steps are
 *        round numbers of miles; the value is still in km.
 *
 * @param km         Current value.
 * @param direction  Positive for bigger, negative for smaller.
 * @return The new value.
 */
uint8_t step_radius_km(uint8_t km, int direction, bool miles = false);

/** @return The radius choice of the given unit nearest to @p km, for when the unit changes. */
uint8_t snap_radius_km(uint8_t km, bool miles);

/** Like step_radius_km(), for seconds per card. */
uint8_t step_card_seconds(uint8_t seconds, int direction);

/** Like step_radius_km(), for brightness in percent. */
uint8_t step_brightness_pct(uint8_t percent, int direction);

/**
 * @brief Position of the chosen network in the lists.
 *
 * @param lists  Saved networks.
 * @param prefs  The viewer's choices.
 * @return The index, or -1 for Auto (also when the chosen name is no longer saved).
 */
int network_index(const SavedLists& lists, const UserPrefs& prefs);

/**
 * @brief Which location is in use.
 *
 * A picked location wins. Otherwise (Match Wi-Fi) it is the usual location of the connected
 * network, or before connecting of the chosen one, or else the first location.
 *
 * @param lists              Saved networks and locations (at least one location).
 * @param prefs              The viewer's choices.
 * @param connected_network  Index of the network joined, or -1 if not known.
 * @return Index into lists.locations.
 */
size_t active_location(const SavedLists& lists, const UserPrefs& prefs, int connected_network);
