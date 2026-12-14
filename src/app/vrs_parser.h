// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file vrs_parser.h
 * @brief Reads a VRS standing-data route file into a RouteRecord.
 *
 * Pure parsing, no networking. File shape (fields used):
 *   {"_airports":[{"iata":"ATL","lat":33.6,"lon":-84.4}, ...]}
 */
#pragma once

#include <cstddef>  // size_t

#include "app/route_record.h"

/**
 * @brief Parses a route file.
 *
 * A route with fewer than 2 or more than route_cfg::kMaxStops airports, or with an airport
 * that has no position, parses successfully with stop_count 0: it is a route we can't use.
 *
 * @param json    File contents. Doesn't need to be null-terminated.
 * @param len     Length of @p json in bytes.
 * @param record  Receives the route. Cleared first.
 * @return True if the text was a route file. False if it is malformed or something else.
 */
bool parse_vrs_route(const char* json, size_t len, RouteRecord* record);
