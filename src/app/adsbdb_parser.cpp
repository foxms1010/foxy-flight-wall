// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_parser.cpp
 * @brief parse_adsbdb_route(): adsbdb JSON -> FlightRoute, using ArduinoJson.
 */
#include "app/adsbdb_parser.h"

#include <ArduinoJson.h>

#include <cstring>  // strlen, memcpy

namespace {

/**
 * @brief Copies a JSON string into a fixed-size buffer, cutting it short if needed.
 *
 * Always null-terminates. A JSON null (or any non-string) gives "".
 *
 * @param dst       Destination buffer.
 * @param dst_size  Size of @p dst in bytes, including room for '\0'. Must be at least 1.
 * @param src       JSON value to copy.
 */
void copy_text(char* dst, size_t dst_size, JsonVariantConst src) {
    const char* text = src.as<const char*>();  // nullptr if src is null or not a string
    size_t len = (text != nullptr) ? strlen(text) : 0;
    if (len > dst_size - 1) {
        len = dst_size - 1;  // leave room for the terminator
    }
    if (len > 0) {
        memcpy(dst, text, len);
    }
    dst[len] = '\0';
}

}  // namespace

/**
 * @brief Parses an adsbdb callsign response. See adsbdb_parser.h.
 *
 * An ArduinoJson filter keeps only the few fields used (airline name, airport code and city),
 * so the rest of the response (coordinates, elevations, full airport names) is never stored.
 * For an unknown callsign, "response" is a plain string; the filter drops it, and the missing
 * "flightroute" object is what makes this return false.
 */
bool parse_adsbdb_route(const char* json, size_t len, FlightRoute* route) {
    if (route == nullptr) {
        return false;
    }
    *route = FlightRoute{};  // start empty, known = false
    if (json == nullptr) {
        return false;
    }

    JsonDocument filter;
    JsonObject wanted = filter["response"]["flightroute"].to<JsonObject>();
    wanted["airline"]["name"] = true;
    wanted["origin"]["iata_code"] = true;
    wanted["origin"]["municipality"] = true;
    wanted["destination"]["iata_code"] = true;
    wanted["destination"]["municipality"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) {
        return false;  // malformed or truncated JSON, or out of memory
    }

    JsonObjectConst found = doc["response"]["flightroute"].as<JsonObjectConst>();
    if (found.isNull()) {
        return false;  // not a route, e.g. {"response":"unknown callsign"}
    }

    copy_text(route->airline, sizeof(route->airline), found["airline"]["name"]);
    copy_text(route->origin_iata, sizeof(route->origin_iata), found["origin"]["iata_code"]);
    copy_text(route->origin_city, sizeof(route->origin_city), found["origin"]["municipality"]);
    copy_text(route->destination_iata, sizeof(route->destination_iata), found["destination"]["iata_code"]);
    copy_text(route->destination_city, sizeof(route->destination_city), found["destination"]["municipality"]);
    route->known = true;
    return true;
}
