// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight.h
 * @brief One aircraft's live state, as reported by an ADS-B feed such as OpenSky.
 *
 * Plain data, no behavior. Text is held in fixed-size char arrays rather than std::string, so a
 * list of flights is one predictable block of memory with no heap allocations: important on
 * the CYD, which has no PSRAM. Values are stored in SI units (metres, m/s); converting to feet
 * or knots is the display's job.
 */
#pragma once

#include <cstddef>  // size_t

/** Sizes of the text fields in Flight, each including the terminating '\0'. */
namespace flight_limits {

/** ICAO 24-bit address as 6 lowercase hex digits, e.g. "adecb6". */
constexpr size_t kIcao24Size = 6 + 1;

/** Callsign: at most 8 characters in ADS-B, e.g. "DAL1132". */
constexpr size_t kCallsignSize = 8 + 1;

/** Country the aircraft is registered in, e.g. "United States". Longer names are cut short. */
constexpr size_t kOriginCountrySize = 31 + 1;

}  // namespace flight_limits

/**
 * @brief An aircraft's identity, position and motion at one moment.
 *
 * Numbers the feed didn't report (OpenSky sends `null`, e.g. no altitude for aircraft on the
 * ground) are stored as NaN. Check them with std::isnan() before displaying.
 */
struct Flight {
    char icao24[flight_limits::kIcao24Size];                ///< Unique aircraft address, hex.
    char callsign[flight_limits::kCallsignSize];            ///< Flight callsign, trimmed; "" if unknown.
    char origin_country[flight_limits::kOriginCountrySize]; ///< Registration country; "" if unknown.
    double latitude_deg;    ///< WGS-84 latitude, degrees north. NaN if unknown.
    double longitude_deg;   ///< WGS-84 longitude, degrees east. NaN if unknown.
    float baro_altitude_m;  ///< Barometric altitude, metres. NaN if unknown.
    float velocity_mps;     ///< Ground speed, metres per second. NaN if unknown.
    float heading_deg;      ///< True track, degrees clockwise from north. NaN if unknown.
    bool on_ground;         ///< True if the aircraft reports being on the ground.
};
