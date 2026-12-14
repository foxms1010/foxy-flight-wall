// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_parser.h
 * @brief Reads adsbdb airline and aircraft responses.
 *
 * Pure parsing, no networking. An unknown code or address answers with a string in place of
 * the record, e.g. `{"response":"unknown airline"}`.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"
#include "app/route_record.h"

/**
 * @brief Parses an adsbdb airline response (https://api.adsbdb.com/v0/airline/<code>):
 *        {"response":[{"name":"Delta Air Lines", ...}]}
 *
 * @param json     Response body. Doesn't need to be null-terminated.
 * @param len      Length of @p json in bytes.
 * @param airline  Receives the name, cut to fit. Cleared when this returns false.
 * @return True if the response named an airline.
 */
bool parse_adsbdb_airline(const char* json, size_t len, AirlineInfo* airline);

/**
 * @brief Parses an adsbdb aircraft response
 *        (https://api.adsbdb.com/v0/aircraft/<icao24>).
 *
 * The type is "<manufacturer> <model>" when that fits AircraftInfo::type, otherwise just the
 * model, so a long maker's name never pushes the model off the card.
 *
 * @param json  Response body. Doesn't need to be null-terminated.
 * @param len   Length of @p json in bytes.
 * @param info  Receives the aircraft. Every field is written (empty, known = false, when this
 *              returns false).
 * @return True if the response held an aircraft record.
 */
bool parse_adsbdb_aircraft(const char* json, size_t len, AircraftInfo* info);
