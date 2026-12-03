// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file opensky_parser.h
 * @brief Turns an OpenSky Network /api/states/all response into Flight records.
 *
 * Pure parsing: no networking, no hardware. Fetching the JSON is a separate job, so this can be
 * tested against saved responses in test/fixtures/.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"

/**
 * @brief Parses an OpenSky states response into a caller-provided array of flights.
 *
 * Reads up to @p max_flights entries from the response's "states" array, in the order OpenSky
 * sent them. Callsigns are trimmed of OpenSky's trailing spaces, and `null` numbers become NaN.
 * Entries that aren't arrays with the expected number of fields are skipped.
 *
 * @param json         Response body. Doesn't need to be null-terminated.
 * @param len          Length of @p json in bytes.
 * @param out          Array that receives the flights. Entries past the return value are
 *                     left untouched.
 * @param max_flights  Capacity of @p out.
 *
 * @return Number of flights written to @p out. 0 if the JSON is malformed, if "states" is
 *         `null` (OpenSky's answer when no aircraft are in the area), or if @p max_flights is 0.
 */
size_t parse_opensky_states(const char* json, size_t len, Flight* out, size_t max_flights);

/**
 * @brief Like parse_opensky_states(), but tells a broken response apart from an empty one.
 *
 * Fetching code needs the difference: "no aircraft in the area" is a good answer, while
 * truncated or garbled JSON is a failed fetch that should leave the old list on screen.
 *
 * @param json         Response body. Doesn't need to be null-terminated.
 * @param len          Length of @p json in bytes.
 * @param out          Array that receives the flights.
 * @param max_flights  Capacity of @p out.
 * @param count        Set to the number of flights written (0 when this returns false).
 *
 * @return True if the response was valid JSON, including `"states": null` (count 0). False if
 *         it could not be parsed, or if @p json, @p out or @p count is null.
 */
bool try_parse_opensky_states(const char* json, size_t len, Flight* out, size_t max_flights, size_t* count);

