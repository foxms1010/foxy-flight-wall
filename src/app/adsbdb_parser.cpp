// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_parser.cpp
 * @brief adsbdb JSON -> AirlineInfo and AircraftInfo, using ArduinoJson.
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
 * @brief Parses an adsbdb airline response. See adsbdb_parser.h.
 *
 * The first entry of the list is used.
 */
bool parse_adsbdb_airline(const char* json, size_t len, AirlineInfo* airline) {
    if (airline == nullptr) {
        return false;
    }
    *airline = AirlineInfo{};
    if (json == nullptr) {
        return false;
    }

    JsonDocument filter;
    filter["response"].add<JsonObject>()["name"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) {
        return false;  // malformed or truncated JSON, or out of memory
    }
    copy_text(airline->name, sizeof(airline->name), doc["response"][0]["name"]);
    return airline->name[0] != '\0';
}

/**
 * @brief Parses an adsbdb aircraft response. See adsbdb_parser.h.
 */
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
