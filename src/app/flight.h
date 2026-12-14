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

/** Airline name, e.g. "Delta Air Lines". Longer names are cut short. */
constexpr size_t kAirlineSize = 24 + 1;

/** IATA airport code, e.g. "ATL": always 3 letters. */
constexpr size_t kIataSize = 3 + 1;

/** Aircraft type, e.g. "Cirrus SR22T". Longer names are cut short. */
constexpr size_t kAircraftTypeSize = 27 + 1;

/** Registered owner of an aircraft. Longer names are cut short. */
constexpr size_t kOwnerSize = 32 + 1;

}  // namespace flight_limits

/**
 * @brief Where a flight is going and who operates it, looked up by callsign.
 *
 * Not part of the ADS-B broadcast: the airports come from the VRS route files and the airline
 * from adsbdb, so it is often missing, and any text field may be empty.
 */
struct FlightRoute {
    bool known;                                       ///< True if the airports below were filled in.
    bool checked;                                     ///< True once it is certain whether there is an airline.
    char airline[flight_limits::kAirlineSize];        ///< Operating airline; "" if not listed.
    char origin_iata[flight_limits::kIataSize];       ///< Departure airport code; "" if unknown.
    char destination_iata[flight_limits::kIataSize];  ///< Arrival airport code; "" if unknown.
    bool has_airports;      ///< True if both airport positions below are known.
    float origin_lat_deg;   ///< Departure airport latitude.
    float origin_lon_deg;   ///< Departure airport longitude.
    float destination_lat_deg;  ///< Arrival airport latitude.
    float destination_lon_deg;  ///< Arrival airport longitude.
};

/**
 * @brief What the aircraft itself is, looked up by its ICAO 24-bit address.
 *
 * From adsbdb's aircraft register, not the ADS-B broadcast. Either text field may be empty.
 */
struct AircraftInfo {
    bool known;                                  ///< True if an aircraft record was found.
    char type[flight_limits::kAircraftTypeSize];  ///< Maker and model; "" if not listed.
    char owner[flight_limits::kOwnerSize];        ///< Registered owner; "" if not listed.
};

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
    FlightRoute route;      ///< Airline and route, filled in separately. route.known is false until then.
    AircraftInfo aircraft;  ///< Type and owner, filled in separately like route.
};
