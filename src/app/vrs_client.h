// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file vrs_client.h
 * @brief Looks up a callsign's route in the VRS standing data, served as one file per callsign
 *        by vrs-standing-data.adsb.lol.
 *
 * The data is submitted by Virtual Radar Server users and published into the public domain
 * (github.com/vradarserver/standing-data). No API key. It does no I/O itself: requests go
 * through HttpClient, so it is tested with a scripted fake. lookup() blocks, so call it from a
 * background task on the device.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/http_client.h"
#include "app/lookup_result.h"
#include "app/route_record.h"

/** Route file location and buffer sizes. */
namespace vrs_cfg {

/** Host, without a trailing slash. */
constexpr const char* kBaseUrl = "https://vrs-standing-data.adsb.lol";

/** printf format for a route file: base URL, the callsign's first two characters, the callsign. */
constexpr const char* kRouteUrlFmt = "%s/routes/%.2s/%s.json";

/** Room for a file. A two-stop one is about 700 bytes, a four-stop one about 1500. */
constexpr size_t kResponseSize = 2048;

/** Room for a request URL. */
constexpr size_t kUrlSize = 96;

}  // namespace vrs_cfg

/**
 * @brief Whether @p callsign is an airline flight's: three capital letters, a digit, then
 *        capital letters or digits, at most 8 in all.
 *
 * Only these have route files, and it keeps odd characters out of URLs.
 *
 * @param callsign  Text to check, may be nullptr.
 * @return True for callsigns like "DAL2334".
 */
bool is_airline_callsign(const char* callsign);

/** Fetches route files. Holds a 2 KB buffer, so create it with static storage. */
class VrsClient {
public:
    /**
     * @param http  Client used for every request. Must outlive this object.
     */
    explicit VrsClient(HttpClient& http);

    /**
     * @brief Fetches the route for a callsign.
     *
     * kUnknown: not an airline callsign (no request made), no file (404), a file with no
     * usable stops, or one too big to hold. kFailed: no network, another error status, or a
     * reply that isn't a route file.
     *
     * @param callsign  Flight callsign such as "DAL2334".
     * @param record    Receives the route when this returns kFound. Cleared otherwise.
     * @return What happened.
     */
    LookupResult lookup(const char* callsign, RouteRecord* record);

private:
    HttpClient& http_;
    char response_[vrs_cfg::kResponseSize];  ///< Body of the latest response.
    char url_[vrs_cfg::kUrlSize];            ///< Request URL being built.
};
