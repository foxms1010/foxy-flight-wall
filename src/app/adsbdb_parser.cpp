// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_parser.cpp
 * @brief parse_adsbdb_route(): adsbdb JSON -> FlightRoute, using ArduinoJson.
 */
#include "app/adsbdb_parser.h"

#include <ArduinoJson.h>

#include <cstdio>   // snprintf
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
 * An ArduinoJson filter keeps only the few fields used (airline name, airport codes and positions),
 * so the rest of the response (elevations, full airport names, cities) is never stored.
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
    wanted["origin"]["latitude"] = true;
    wanted["origin"]["longitude"] = true;
    wanted["destination"]["iata_code"] = true;
    wanted["destination"]["latitude"] = true;
    wanted["destination"]["longitude"] = true;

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
    copy_text(route->destination_iata, sizeof(route->destination_iata), found["destination"]["iata_code"]);
    // All four numbers, or the route can't be checked against the aircraft's position.
    const JsonVariantConst coords[] = {found["origin"]["latitude"], found["origin"]["longitude"],
                                       found["destination"]["latitude"], found["destination"]["longitude"]};
    route->has_airports = true;
    for (const JsonVariantConst& value : coords) {
        route->has_airports = route->has_airports && value.is<float>();
    }
    if (route->has_airports) {
        route->origin_lat_deg = coords[0].as<float>();
        route->origin_lon_deg = coords[1].as<float>();
        route->destination_lat_deg = coords[2].as<float>();
        route->destination_lon_deg = coords[3].as<float>();
    }
    route->known = true;
    return true;
}

bool parse_adsbdb_aircraft(const char* json, size_t len, AircraftInfo* info) {
    if (info == nullptr) {
        return false;
    }
    *info = AircraftInfo{};  // start empty, known = false
    if (json == nullptr) {
        return false;
    }

    // Keep only the three fields used; the rest includes long photo URLs.
    JsonDocument filter;
    JsonObject wanted = filter["response"]["aircraft"].to<JsonObject>();
    wanted["manufacturer"] = true;
    wanted["type"] = true;
    wanted["registered_owner"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) {
        return false;
    }

    JsonObjectConst found = doc["response"]["aircraft"].as<JsonObjectConst>();
    if (found.isNull()) {
        return false;  // e.g. {"response":"unknown aircraft"}
    }

    const char* maker = found["manufacturer"] | "";
    const char* model = found["type"] | "";
    // "Maker Model" if both exist and fit; otherwise the model, which says more than the maker.
    const bool both = maker[0] != '\0' && model[0] != '\0';
    if (both && strlen(maker) + 1 + strlen(model) < sizeof(info->type)) {
        snprintf(info->type, sizeof(info->type), "%s %s", maker, model);
    } else {
        copy_text(info->type, sizeof(info->type), found[model[0] != '\0' ? "type" : "manufacturer"]);
    }
    copy_text(info->owner, sizeof(info->owner), found["registered_owner"]);
    info->known = true;
    return true;
}
