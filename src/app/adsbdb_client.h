// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file adsbdb_client.h
 * @brief Looks up airlines (by ICAO code) and aircraft (by ICAO 24-bit address) on adsbdb
 *        (api.adsbdb.com).
 *
 * Like OpenSkyFetcher it does no I/O itself: requests go through HttpClient and parsing through
 * adsbdb_parser.h, so it is tested with a scripted fake client. adsbdb needs no API key.
 * Lookups block, so call them from a background task on the device.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/flight.h"
#include "app/http_client.h"
#include "app/lookup_result.h"
#include "app/route_record.h"

/** adsbdb endpoint and buffer sizes. */
namespace adsbdb_cfg {

/** API host, without a trailing slash. */
constexpr const char* kBaseUrl = "https://api.adsbdb.com";

/** printf format for an airline URL: base URL, then the ICAO airline code. */
constexpr const char* kAirlineUrlFmt = "%s/v0/airline/%s";

/** printf format for an aircraft URL: base URL, then the ICAO 24-bit address. */
constexpr const char* kAircraftUrlFmt = "%s/v0/aircraft/%s";

/** Room for a response body. Real ones are about 700 bytes; bigger ones count as a failure. */
constexpr size_t kResponseSize = 2048;

/** Room for a request URL. */
constexpr size_t kUrlSize = 96;

}  // namespace adsbdb_cfg

/** Fetches airlines and aircraft from adsbdb. Holds a 2 KB buffer, so create it with static storage. */
class AdsbdbClient {
public:
    /**
     * @param http  Client used for every request. Must outlive this object.
     */
    explicit AdsbdbClient(HttpClient& http);

    /**
     * @brief Asks adsbdb for the airline with an ICAO code.
     *
     * A code that isn't 3 capital letters is answered kUnknown without any request. An HTTP
     * 404 or 400 from adsbdb also means kUnknown; any other error status, a missing network or
     * an unreadable reply means kFailed.
     *
     * @param code     ICAO airline code such as "DAL".
     * @param airline  Receives the airline when this returns kFound. Cleared otherwise.
     * @return What happened.
     */
    LookupResult lookup_airline(const char* code, AirlineInfo* airline);

    /**
     * @brief Asks adsbdb for an aircraft's type and registered owner.
     *
     * Answers like lookup_airline(). An address that isn't 6 hex digits is kUnknown with no request.
     *
     * @param icao24  ICAO 24-bit address such as "adecb6".
     * @param info    Receives the aircraft when this returns kFound. Cleared otherwise.
     * @return What happened.
     */
    LookupResult lookup_aircraft(const char* icao24, AircraftInfo* info);

private:
    /**
     * @brief Builds the URL, sends the GET and sorts the answer into found / unknown / failed.
     *
     * @param url_fmt   printf format taking the base URL, then @p key.
     * @param key       Airline code or address, already checked to be safe in a URL.
     * @param body_len  Receives the length of the body in response_ when this returns kFound.
     * @return kFound means "a 200 body is waiting to be parsed".
     */
    LookupResult get(const char* url_fmt, const char* key, size_t* body_len);

    HttpClient& http_;
    char response_[adsbdb_cfg::kResponseSize];  ///< Body of the latest response.
    char url_[adsbdb_cfg::kUrlSize];            ///< Request URL being built.
};
