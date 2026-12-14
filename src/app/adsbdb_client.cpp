// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_client.cpp
 * @brief adsbdb airline and aircraft lookups over HttpClient. See adsbdb_client.h.
 */
#include "app/adsbdb_client.h"

#include <cstdio>   // snprintf
#include <cstring>  // strlen, strspn

#include "app/adsbdb_parser.h"

namespace {

/** HTTP status adsbdb uses for "no such callsign". */
constexpr int kStatusNotFound = 404;

/** HTTP status adsbdb uses for "not a valid callsign". */
constexpr int kStatusBadRequest = 400;

/** HTTP status for success. */
constexpr int kStatusOk = 200;

/**
 * @brief Whether @p code is exactly 3 capital letters, as ICAO airline codes are.
 *
 * Also what keeps characters like '/', '?' and spaces out of the request URL.
 *
 * @param code  Text to check, may be nullptr.
 * @return True if it is safe to put in the URL.
 */
bool is_airline_code(const char* code) {
    return code != nullptr && strlen(code) == route_cfg::kAirlineCodeSize - 1 &&
           strspn(code, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") == route_cfg::kAirlineCodeSize - 1;
}

/**
 * @brief Whether @p icao24 is exactly 6 hex digits.
 *
 * @param icao24  Text to check, may be nullptr.
 * @return True if it is safe to put in the URL.
 */
bool is_icao24(const char* icao24) {
    if (icao24 == nullptr || strlen(icao24) != flight_limits::kIcao24Size - 1) {
        return false;
    }
    return strspn(icao24, "0123456789abcdefABCDEF") == flight_limits::kIcao24Size - 1;
}

}  // namespace

/**
 * @brief Stores the HTTP client. No requests until lookup().
 */
AdsbdbClient::AdsbdbClient(HttpClient& http) : http_(http) {
    response_[0] = '\0';
    url_[0] = '\0';
}

/**
 * @brief One GET, with adsbdb's status codes turned into a LookupResult. See adsbdb_client.h.
 */
LookupResult AdsbdbClient::get(const char* url_fmt, const char* key, size_t* body_len) {
    const int len = snprintf(url_, sizeof(url_), url_fmt, adsbdb_cfg::kBaseUrl, key);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(url_)) {
        return LookupResult::kFailed;
    }

    const HttpRequest request{HttpMethod::kGet, url_, nullptr, nullptr};
    HttpResponse response{};
    if (!http_.send(request, response_, sizeof(response_), &response)) {
        return LookupResult::kFailed;  // no network
    }
    if (response.truncated) {
        return LookupResult::kFailed;  // half a JSON document is worse than none
    }
    if (response.status == kStatusNotFound || response.status == kStatusBadRequest) {
        return LookupResult::kUnknown;  // adsbdb's definite "I don't know this one"
    }
    if (response.status != kStatusOk) {
        return LookupResult::kFailed;  // server trouble: try again later
    }
    *body_len = response.body_len;
    return LookupResult::kFound;
}

/**
 * @brief Looks up one airline. See adsbdb_client.h.
 */
LookupResult AdsbdbClient::lookup_airline(const char* code, AirlineInfo* airline) {
    *airline = AirlineInfo{};  // always hand back a clean name unless we find one
    if (!is_airline_code(code)) {
        return LookupResult::kUnknown;  // can't be real: don't spend a request on it
    }
    size_t body_len = 0;
    const LookupResult result = get(adsbdb_cfg::kAirlineUrlFmt, code, &body_len);
    if (result != LookupResult::kFound) {
        return result;
    }
    // A 200 without an airline is unexpected (unknown codes get a 404): retry it later.
    return parse_adsbdb_airline(response_, body_len, airline) ? LookupResult::kFound : LookupResult::kFailed;
}

/**
 * @brief Looks up one aircraft. See adsbdb_client.h.
 */
LookupResult AdsbdbClient::lookup_aircraft(const char* icao24, AircraftInfo* info) {
    *info = AircraftInfo{};
    if (!is_icao24(icao24)) {
        return LookupResult::kUnknown;
    }
    size_t body_len = 0;
    const LookupResult result = get(adsbdb_cfg::kAircraftUrlFmt, icao24, &body_len);
    if (result != LookupResult::kFound) {
        return result;
    }
    return parse_adsbdb_aircraft(response_, body_len, info) ? LookupResult::kFound : LookupResult::kFailed;
}
