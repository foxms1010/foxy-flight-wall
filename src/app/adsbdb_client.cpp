// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_client.cpp
 * @brief adsbdb callsign lookup over HttpClient. See adsbdb_client.h.
 */
#include "app/adsbdb_client.h"

#include <cstdio>   // snprintf
#include <cstring>  // strlen

#include "app/adsbdb_parser.h"

namespace {

/** HTTP status adsbdb uses for "no such callsign". */
constexpr int kStatusNotFound = 404;

/** HTTP status adsbdb uses for "not a valid callsign". */
constexpr int kStatusBadRequest = 400;

/** HTTP status for success. */
constexpr int kStatusOk = 200;

/**
 * @brief Whether @p callsign could be a real flight callsign: 1 to 8 letters or digits.
 *
 * Also what keeps characters like '/', '?' and spaces out of the request URL.
 *
 * @param callsign  Text to check, may be nullptr.
 * @return True if it is safe to put in the URL.
 */
bool is_plausible_callsign(const char* callsign) {
    if (callsign == nullptr) {
        return false;
    }
    const size_t len = strlen(callsign);
    if (len == 0 || len > flight_limits::kCallsignSize - 1) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        const char c = callsign[i];
        const bool alnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!alnum) {
            return false;
        }
    }
    return true;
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
 * @brief Looks up one callsign. See adsbdb_client.h.
 */
RouteLookup AdsbdbClient::lookup(const char* callsign, FlightRoute* route) {
    *route = FlightRoute{};  // always hand back a clean route unless we find one
    if (!is_plausible_callsign(callsign)) {
        return RouteLookup::kUnknown;  // can't be real: don't spend a request on it
    }

    const int len = snprintf(url_, sizeof(url_), adsbdb_cfg::kCallsignUrlFmt, adsbdb_cfg::kBaseUrl, callsign);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(url_)) {
        return RouteLookup::kFailed;
    }

    const HttpRequest request{HttpMethod::kGet, url_, nullptr, nullptr};
    HttpResponse response{};
    if (!http_.send(request, response_, sizeof(response_), &response)) {
        return RouteLookup::kFailed;  // no network
    }
    if (response.truncated) {
        return RouteLookup::kFailed;  // half a JSON document is worse than none
    }

    if (response.status == kStatusNotFound || response.status == kStatusBadRequest) {
        return RouteLookup::kUnknown;  // adsbdb's definite "I don't know this callsign"
    }
    if (response.status != kStatusOk) {
        return RouteLookup::kFailed;  // server trouble: try again later
    }

    // A 200 that isn't a route is unexpected (unknown callsigns get a 404), so it is treated as
    // a failure to retry rather than remembered as "unknown".
    return parse_adsbdb_route(response_, response.body_len, route) ? RouteLookup::kFound : RouteLookup::kFailed;
}
