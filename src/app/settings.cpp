// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file settings.cpp
 * @brief Settings model. See settings.h.
 */
#include "app/settings.h"

#include "app/quiet_hours.h"

#include <cstring>  // strcmp, memchr

namespace {

/**
 * @brief Whether @p value is one of the allowed steps.
 *
 * @param steps  Allowed values.
 * @param value  Value to check.
 * @return True if it is one of them.
 */
template <size_t N>
bool is_step(const uint8_t (&steps)[N], uint8_t value) {
    for (const uint8_t step : steps) {
        if (step == value) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Moves to the neighbouring step, stopping at the ends.
 *
 * @param steps      Allowed values, smallest first.
 * @param value      Current value.
 * @param direction  Positive for the next bigger one, negative for the next smaller.
 * @return The new value.
 */
template <size_t N>
uint8_t step(const uint8_t (&steps)[N], uint8_t value, int direction) {
    if (direction > 0) {
        for (size_t i = 0; i < N; ++i) {
            if (steps[i] > value) {
                return steps[i];
            }
        }
        return steps[N - 1];
    }
    for (size_t i = N; i > 0; --i) {
        if (steps[i - 1] < value) {
            return steps[i - 1];
        }
    }
    return steps[0];
}

/**
 * @brief Position of the location with a name.
 *
 * @param lists  Saved locations.
 * @param name   Name to find; may be nullptr or "".
 * @return The index, or -1.
 */
int location_named(const SavedLists& lists, const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return -1;
    }
    for (size_t i = 0; i < lists.location_count; ++i) {
        if (strcmp(lists.locations[i].name, name) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

}  // namespace

/** See settings.h. */
UserPrefs prefs_defaults() {
    UserPrefs prefs{};
    prefs.version = settings_cfg::kPrefsVersion;
    prefs.radius_km = settings_cfg::kDefaultRadiusKm;
    prefs.miles = settings_cfg::kDefaultMiles;
    prefs.screen_off_minute = quiet::kNever;
    prefs.screen_on_minute = quiet::kDefaultOnMinute;
    prefs.card_seconds = settings_cfg::kDefaultCardSeconds;
    prefs.brightness_pct = settings_cfg::kDefaultBrightnessPct;
    return prefs;
}

/** See settings.h. */
UserPrefs prefs_load(SettingsStore& store) {
    UserPrefs prefs{};
    if (!store.load(&prefs, sizeof(prefs)) || prefs.version != settings_cfg::kPrefsVersion) {
        return prefs_defaults();
    }
    const UserPrefs fallback = prefs_defaults();
    if (!is_step(settings_cfg::kRadiusStepsKm, prefs.radius_km) &&
        !is_step(settings_cfg::kRadiusStepsMilesAsKm, prefs.radius_km)) {
        prefs.radius_km = fallback.radius_km;
    }
    if (!is_step(settings_cfg::kCardSecondsSteps, prefs.card_seconds)) {
        prefs.card_seconds = fallback.card_seconds;
    }
    if (!is_step(settings_cfg::kBrightnessStepsPct, prefs.brightness_pct)) {
        prefs.brightness_pct = fallback.brightness_pct;
    }
    if (prefs.screen_off_minute > quiet::kNever) {
        prefs.screen_off_minute = fallback.screen_off_minute;
    }
    if (prefs.screen_on_minute >= quiet::kNever) {
        prefs.screen_on_minute = fallback.screen_on_minute;
    }
    prefs.network[sizeof(prefs.network) - 1] = '\0';  // saved bytes may not be terminated
    prefs.location[sizeof(prefs.location) - 1] = '\0';
    return prefs;
}

/** See settings.h. */
void prefs_save(SettingsStore& store, const UserPrefs& prefs) { store.save(&prefs, sizeof(prefs)); }

/** See settings.h. */
uint8_t step_radius_km(uint8_t km, int direction, bool miles) {
    return miles ? step(settings_cfg::kRadiusStepsMilesAsKm, km, direction)
                 : step(settings_cfg::kRadiusStepsKm, km, direction);
}

/** See settings.h. */
uint8_t snap_radius_km(uint8_t km, bool miles) {
    // The nearest choice is either the first one at or above km, or the one below that.
    const uint8_t above = is_step(settings_cfg::kRadiusStepsKm, km) && !miles
                              ? km
                              : step_radius_km(static_cast<uint8_t>(km - 1), +1, miles);
    const uint8_t below = step_radius_km(above, -1, miles);
    return (above > km && km - below < above - km) ? below : above;
}

/** See settings.h. */
uint8_t step_card_seconds(uint8_t seconds, int direction) {
    return step(settings_cfg::kCardSecondsSteps, seconds, direction);
}

/** See settings.h. */
uint8_t step_brightness_pct(uint8_t percent, int direction) {
    return step(settings_cfg::kBrightnessStepsPct, percent, direction);
}

/** See settings.h. */
int network_index(const SavedLists& lists, const UserPrefs& prefs) {
    for (size_t i = 0; i < lists.network_count; ++i) {
        if (strcmp(lists.networks[i].name, prefs.network) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/** See settings.h. */
size_t active_location(const SavedLists& lists, const UserPrefs& prefs, int connected_network) {
    int found = location_named(lists, prefs.location);
    if (found < 0) {
        int network = connected_network;
        if (network < 0 || static_cast<size_t>(network) >= lists.network_count) {
            network = network_index(lists, prefs);
        }
        if (network >= 0) {
            found = location_named(lists, lists.networks[network].usual_location);
        }
    }
    return found >= 0 ? static_cast<size_t>(found) : 0;
}
