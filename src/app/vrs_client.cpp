// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file vrs_client.cpp
 * @brief VRS route file lookup over HttpClient. See vrs_client.h.
 */
#include "app/vrs_client.h"

#include <cstdio>   // snprintf
#include <cstring>  // strlen

#include "app/flight.h"
#include "app/vrs_parser.h"

namespace {

/** HTTP status for success. */
constexpr int kStatusOk = 200;

/** HTTP status for "no such file". */
constexpr int kStatusNotFound = 404;

/** Letters at the start of an airline callsign. */
constexpr size_t kPrefixLetters = route_cfg::kAirlineCodeSize - 1;

}  // namespace

/**
 * @brief Checks the shape of a callsign. See vrs_client.h.
 */
bool is_airline_callsign(const char* callsign) {
    if (callsign == nullptr) {
        return false;
    }
    const size_t len = strlen(callsign);
    if (len <= kPrefixLetters || len > flight_limits::kCallsignSize - 1) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        const char c = callsign[i];
        const bool letter = c >= 'A' && c <= 'Z';
        const bool digit = c >= '0' && c <= '9';
        const bool ok = (i < kPrefixLetters) ? letter : (i == kPrefixLetters) ? digit : (letter || digit);
        if (!ok) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Stores the HTTP client. No requests until lookup().
 */
VrsClient::VrsClient(HttpClient& http) : http_(http) {
    response_[0] = '\0';
    url_[0] = '\0';
}

/**
 * @brief Looks up one callsign. See vrs_client.h.
 */
LookupResult VrsClient::lookup(const char* callsign, RouteRecord* record) {
    *record = RouteRecord{};
    if (!is_airline_callsign(callsign)) {
        return LookupResult::kUnknown;
    }
    const int len = snprintf(url_, sizeof(url_), vrs_cfg::kRouteUrlFmt, vrs_cfg::kBaseUrl, callsign, callsign);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(url_)) {
        return LookupResult::kFailed;
    }

    const HttpRequest request{HttpMethod::kGet, url_, nullptr, nullptr};
    HttpResponse response{};
    if (!http_.send(request, response_, sizeof(response_), &response)) {
        return LookupResult::kFailed;  // no network
    }
    if (response.status == kStatusNotFound) {
        return LookupResult::kUnknown;
    }
    if (response.status != kStatusOk) {
        return LookupResult::kFailed;
    }
    if (response.truncated) {
        return LookupResult::kUnknown;  // it would be too big next time too
    }
    if (!parse_vrs_route(response_, response.body_len, record)) {
        return LookupResult::kFailed;
    }
    return record->stop_count > 0 ? LookupResult::kFound : LookupResult::kUnknown;
}
