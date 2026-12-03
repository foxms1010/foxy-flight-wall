// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_list.cpp
 * @brief Filtering and closest-first sorting of flight lists.
 */
#include "app/flight_list.h"

#include <algorithm>  // std::sort
#include <cmath>      // std::isnan

/**
 * @brief Reads a flight's position. See flight_list.h.
 */
GeoPoint flight_position(const Flight& flight) {
    return GeoPoint{flight.latitude_deg, flight.longitude_deg};
}

/**
 * @brief The rule for which aircraft get a card. See flight_list.h.
 */
bool is_shown(const Flight& flight) {
    const bool has_position = !std::isnan(flight.latitude_deg) && !std::isnan(flight.longitude_deg);
    return !flight.on_ground && has_position;
}

/**
 * @brief Filters to airborne flights with a position, then sorts by distance. See flight_list.h.
 *
 * Two passes: first compact the keepers to the front (like std::remove_if), then sort just
 * that part. Distances are recomputed in the comparison; for a few dozen flights that's cheap
 * and avoids storing a distance in every Flight.
 */
size_t select_airborne_by_distance(Flight* flights, size_t count, GeoPoint observer) {
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i) {
        if (is_shown(flights[i])) {
            flights[kept] = flights[i];  // safe when kept == i: copying onto itself
            ++kept;
        }
    }

    std::sort(flights, flights + kept, [observer](const Flight& a, const Flight& b) {
        return geo::distance_km(observer, flight_position(a)) <
               geo::distance_km(observer, flight_position(b));
    });
    return kept;
}
