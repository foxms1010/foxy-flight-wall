// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file vrs_parser.cpp
 * @brief parse_vrs_route(): route file JSON -> RouteRecord, using ArduinoJson.
 */
#include "app/vrs_parser.h"

#include <ArduinoJson.h>

#include <cstdio>  // snprintf

/**
 * @brief Parses a route file. See vrs_parser.h.
 *
 * The ArduinoJson filter keeps only each airport's code and position; names, cities and
 * elevations are never stored.
 */
bool parse_vrs_route(const char* json, size_t len, RouteRecord* record) {
    if (record == nullptr) {
        return false;
    }
    *record = RouteRecord{};
    if (json == nullptr) {
        return false;
    }

    JsonDocument filter;
    JsonObject wanted = filter["_airports"].add<JsonObject>();  // applies to every array entry
    wanted["iata"] = true;
    wanted["lat"] = true;
    wanted["lon"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) {
        return false;  // malformed or truncated JSON, or out of memory
    }
    const JsonArrayConst airports = doc["_airports"].as<JsonArrayConst>();
    if (airports.isNull()) {
        return false;
    }
    if (airports.size() < 2 || airports.size() > route_cfg::kMaxStops) {
        return true;  // a route, but not one we can use
    }

    RouteRecord found{};
    for (const JsonObjectConst airport : airports) {
        if (!airport["lat"].is<float>() || !airport["lon"].is<float>()) {
            return true;  // can't check a leg without both ends
        }
        RouteStop& stop = found.stops[found.stop_count++];
        snprintf(stop.iata, sizeof(stop.iata), "%s", airport["iata"] | "");
        stop.lat_deg = airport["lat"].as<float>();
        stop.lon_deg = airport["lon"].as<float>();
    }
    *record = found;
    return true;
}
