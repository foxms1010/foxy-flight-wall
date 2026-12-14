// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_parser.h
 * @brief Reads an adsbdb "callsign" response into a FlightRoute.
 *
 * Pure parsing, no networking, tested against saved responses in test/fixtures/.
 * Response shape (https://api.adsbdb.com/v0/callsign/<callsign>):
 *   {"response":{"flightroute":{"airline":{"name":...}|null,
 *                               "origin":{"iata_code":...,"latitude":...,"longitude":...},
 *                               "destination":{...}}}}
 * An unknown callsign answers `{"response":"unknown callsign"}` (a string, not an object).
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"

/**
 * @brief Parses an adsbdb callsign response.
 *
 * Text is cut to fit the FlightRoute fields. A missing or null airline or airport leaves
 * that field empty without failing the parse.
 *
 * @param json   Response body. Doesn't need to be null-terminated.
 * @param len    Length of @p json in bytes.
 * @param route  Receives the route. Every field is written (empty, known = false, when this
 *               returns false).
 *
 * @return True if the response held a flight route (route->known is then true). False if the
 *         JSON is malformed or the response is not a route (for example "unknown callsign").
 */
bool parse_adsbdb_route(const char* json, size_t len, FlightRoute* route);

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
