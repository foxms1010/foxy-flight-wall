// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0
// Adapted from TheFlightWall (AxisNimble), modified.

/**
 * @file opensky_fetcher.h
 * @brief Gets the aircraft around a point from the OpenSky Network, using OAuth.
 *
 * The request flow follows TheFlightWall's OpenSkyFetcher: exchange the OAuth client ID and
 * secret for a short-lived access token, query /api/states/all for a box around the viewer,
 * and retry once with a fresh token if the server answers 401. Unlike the original, this class
 * does no I/O itself: all networking goes through HttpClient and all parsing through
 * opensky_parser.h, so it is tested with a fake client and the saved fixture.
 *
 * fetch() blocks until done. Run it off the UI thread on the device.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/flight.h"
#include "app/geo.h"
#include "app/http_client.h"

/** OpenSky endpoints and buffer sizes. */
namespace opensky_cfg {

/** OAuth token endpoint (client-credentials grant). */
constexpr const char* kTokenUrl =
    "https://auth.opensky-network.org/auth/realms/opensky-network/protocol/openid-connect/token";

/** API host, without a trailing slash. */
constexpr const char* kBaseUrl = "https://opensky-network.org";

/** printf format for the states query: base URL, then lamin, lamax, lomin, lomax in degrees. */
constexpr const char* kStatesUrlFmt =
    "%s/api/states/all?lamin=%.6f&lamax=%.6f&lomin=%.6f&lomax=%.6f";

/** Form body for the token request: client ID, then client secret, both already URL-encoded. */
constexpr const char* kTokenFormFmt = "grant_type=client_credentials&client_id=%s&client_secret=%s";

/** Longest access token kept, including the terminator. Real tokens are about 1 KB. */
constexpr size_t kTokenSize = 2048;

/** Largest response body accepted. Bigger ones are treated as a failed fetch. */
constexpr size_t kResponseSize = 16 * 1024;

/** Room for a request URL. */
constexpr size_t kUrlSize = 256;

/** Room for the form body of a token request. */
constexpr size_t kFormSize = 512;

/** Tokens are refreshed this long before they expire, in ms. */
constexpr uint32_t kTokenSkewMs = 60 * 1000;

/** Token lifetime assumed when the server doesn't say, in seconds. */
constexpr uint32_t kDefaultTokenLifetimeS = 1800;

}  // namespace opensky_cfg

/** What to fetch and with which credentials. Strings must outlive the fetcher. */
struct OpenSkyConfig {
    const char* client_id;      ///< OpenSky OAuth client ID.
    const char* client_secret;  ///< OpenSky OAuth client secret.
    GeoPoint observer;          ///< Center of the search area; distances are measured from here.
    double radius_km;           ///< Only aircraft within this distance are returned.
};

/**
 * @brief Fetches aircraft from OpenSky, caching the OAuth token between calls.
 *
 * Holds about 20 KB of buffers (response, token), so create one instance with static storage
 * instead of on a task's stack.
 */
class OpenSkyFetcher {
public:
    /**
     * @param http    Client used for every request. Must outlive the fetcher.
     * @param config  What to fetch. Copied (the strings it points to are not).
     */
    OpenSkyFetcher(HttpClient& http, const OpenSkyConfig& config);

    /**
     * @brief Gets the aircraft within the configured radius.
     *
     * Reuses the cached token while it's valid, otherwise requests a new one first. If the
     * server rejects the token (401), gets a new one and tries once more. Aircraft outside the
     * radius (the search box's corners) are dropped. The list is raw: not sorted, and still
     * including aircraft on the ground.
     *
     * @param now_ms       Current time, used to decide whether the token has expired.
     * @param out          Array that receives the flights.
     * @param max_flights  Capacity of @p out.
     * @param count        Set to the number of flights written when this returns true.
     *
     * @return True on success, including "no aircraft in the area" (count 0). False if the
     *         token request or the query failed, or the response was cut off or not valid
     *         JSON; @p out and @p count are then left untouched.
     */
    bool fetch(uint32_t now_ms, Flight* out, size_t max_flights, size_t* count);

    /**
     * @brief Moves the search area. Call from the same thread as fetch().
     *
     * @param observer   New centre.
     * @param radius_km  New radius.
     */
    void set_area(GeoPoint observer, double radius_km) {
        config_.observer = observer;
        config_.radius_km = radius_km;
    }

private:
    bool ensure_token(uint32_t now_ms);
    bool request_token(uint32_t now_ms);
    bool query_states(int* status, size_t* body_len);

    HttpClient& http_;
    OpenSkyConfig config_;
    char token_[opensky_cfg::kTokenSize] = "";   ///< Cached access token. Empty if none.
    bool has_token_ = false;                     ///< True while token_ holds a usable token.
    uint32_t token_obtained_ms_ = 0;             ///< When token_ was received.
    uint32_t token_lifetime_ms_ = 0;             ///< How long token_ stays usable after that.
    char response_[opensky_cfg::kResponseSize];  ///< Body of the latest response.
    char url_[opensky_cfg::kUrlSize];            ///< Request URL being built.
    char form_[opensky_cfg::kFormSize];          ///< Token request body being built.
};
