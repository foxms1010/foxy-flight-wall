// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file opensky_parser.cpp
 * @brief parse_opensky_states(): OpenSky JSON → Flight, using ArduinoJson.
 *
 * OpenSky sends each aircraft as a JSON array of values in fixed positions (a "state vector"),
 * not as an object with named keys. The positions are documented at
 * https://openskynetwork.github.io/opensky-api/rest.html#all-state-vectors and named below.
 */
#include "app/opensky_parser.h"

#include <ArduinoJson.h>

#include <cmath>    // NAN
#include <cstring>  // strlen, memcpy

namespace {

/** Positions of the fields used here, inside one OpenSky state-vector array. */
namespace opensky_idx {
constexpr size_t kIcao24 = 0;         ///< string: ICAO 24-bit address, hex
constexpr size_t kCallsign = 1;       ///< string or null: callsign, padded with spaces to 8
constexpr size_t kOriginCountry = 2;  ///< string: country of registration
constexpr size_t kLongitude = 5;      ///< number or null: degrees east (comes before latitude)
constexpr size_t kLatitude = 6;       ///< number or null: degrees north
constexpr size_t kBaroAltitude = 7;   ///< number or null: barometric altitude, metres
constexpr size_t kOnGround = 8;       ///< bool: true if on the ground
constexpr size_t kVelocity = 9;       ///< number or null: ground speed, m/s
constexpr size_t kTrueTrack = 10;     ///< number or null: heading, degrees from north

/**
 * Fields in a complete state vector. OpenSky sends 17 (18 with the optional category). Shorter
 * arrays are treated as malformed and skipped.
 */
constexpr size_t kFieldCount = 17;
}  // namespace opensky_idx

/**
 * @brief Copies a JSON string into a fixed-size buffer, dropping trailing spaces.
 *
 * Always null-terminates. Text longer than the buffer is cut short. A JSON null (or any
 * non-string) gives "".
 *
 * @param dst       Destination buffer.
 * @param dst_size  Size of @p dst in bytes, including room for '\0'. Must be at least 1.
 * @param src       JSON value to copy.
 */
void copy_trimmed(char* dst, size_t dst_size, JsonVariantConst src) {
    const char* text = src.as<const char*>();  // nullptr if src is null or not a string
    size_t len = (text != nullptr) ? strlen(text) : 0;
    while (len > 0 && text[len - 1] == ' ') {
        --len;  // OpenSky pads callsigns to 8 characters with trailing spaces
    }
    if (len > dst_size - 1) {
        len = dst_size - 1;  // leave room for the terminator
    }
    if (len > 0) {
        memcpy(dst, text, len);
    }
    dst[len] = '\0';
}

/**
 * @brief Reads a JSON number, mapping null (or a non-number) to NaN.
 *
 * @param src  JSON value to read.
 * @return The number as a double, or NaN if it's missing.
 */
double number_or_nan(JsonVariantConst src) {
    return src.is<double>() ? src.as<double>() : NAN;  // is<double>() is true for any JSON number
}

/**
 * @brief Fills one Flight from one OpenSky state-vector array.
 *
 * @param state  The state-vector array; must have at least opensky_idx::kFieldCount entries.
 * @param out    Flight to fill. Every member is written (the route is cleared).
 */
void fill_flight(JsonArrayConst state, Flight& out) {
    copy_trimmed(out.icao24, sizeof(out.icao24), state[opensky_idx::kIcao24]);
    copy_trimmed(out.callsign, sizeof(out.callsign), state[opensky_idx::kCallsign]);
    copy_trimmed(out.origin_country, sizeof(out.origin_country), state[opensky_idx::kOriginCountry]);
    out.latitude_deg = number_or_nan(state[opensky_idx::kLatitude]);
    out.longitude_deg = number_or_nan(state[opensky_idx::kLongitude]);
    out.baro_altitude_m = static_cast<float>(number_or_nan(state[opensky_idx::kBaroAltitude]));
    out.velocity_mps = static_cast<float>(number_or_nan(state[opensky_idx::kVelocity]));
    out.heading_deg = static_cast<float>(number_or_nan(state[opensky_idx::kTrueTrack]));
    out.on_ground = state[opensky_idx::kOnGround].as<bool>();  // null reads as false
    out.route = FlightRoute{};  // the route comes from a separate lookup; start with none
}

}  // namespace

/**
 * @brief Parses an OpenSky states response, reporting whether the JSON was valid.
 *
 * Uses an ArduinoJson filter so only the "states" array is kept in memory; the rest of the
 * response ("time") is skipped while parsing. See opensky_parser.h.
 */
bool try_parse_opensky_states(const char* json, size_t len, Flight* out, size_t max_flights, size_t* count) {
    if (json == nullptr || out == nullptr || count == nullptr) {
        return false;
    }
    *count = 0;
    if (max_flights == 0) {
        return true;  // nothing to write, and nothing wrong with the request
    }

    JsonDocument filter;
    filter["states"] = true;  // keep "states" (and everything inside it), drop other keys

    JsonDocument doc;
    const DeserializationError err =
        deserializeJson(doc, json, len, DeserializationOption::Filter(filter));
    if (err) {
        return false;  // malformed or truncated JSON, or out of memory
    }

    JsonArrayConst states = doc["states"];  // null JsonArray if "states" is null or missing
    size_t written = 0;
    for (JsonVariantConst entry : states) {  // iterating a null array does nothing
        if (written == max_flights) {
            break;
        }
        JsonArrayConst state = entry.as<JsonArrayConst>();
        if (state.isNull() || state.size() < opensky_idx::kFieldCount) {
            continue;  // not a state vector; skip it rather than fail the whole response
        }
        fill_flight(state, out[written]);
        ++written;
    }
    *count = written;
    return true;
}

/**
 * @brief Parses an OpenSky states response into a caller-provided array. See opensky_parser.h.
 *
 * Thin wrapper over try_parse_opensky_states() that folds "invalid" into 0 flights.
 */
size_t parse_opensky_states(const char* json, size_t len, Flight* out, size_t max_flights) {
    size_t count = 0;
    try_parse_opensky_states(json, len, out, max_flights, &count);
    return count;
}
