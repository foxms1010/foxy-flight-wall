// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0
// Adapted from TheFlightWall (AxisNimble), modified.

/**
 * @file opensky_fetcher.cpp
 * @brief OpenSky OAuth token handling, states query and response filtering.
 *        See opensky_fetcher.h.
 */
#include "app/opensky_fetcher.h"

#include <ArduinoJson.h>

#include <cstdio>   // snprintf
#include <cstring>  // strlen, memcpy

#include "app/opensky_parser.h"

namespace {

/** Room for a URL-encoded client ID or secret (each source character can grow to 3). */
constexpr size_t kEncodedFieldSize = 256;

/** Longest token lifetime honored, in seconds, so converting to ms can't overflow 32 bits. */
constexpr uint32_t kMaxTokenLifetimeS = 24 * 60 * 60;

/** Milliseconds per second. */
constexpr uint32_t kMsPerSecond = 1000;

/**
 * @brief Percent-encodes @p src for use in a URL-encoded form body.
 *
 * Letters, digits and "-_.~" pass through; every other byte becomes %XX. Credentials can
 * contain characters like '&' and '=' that would otherwise corrupt the body.
 *
 * @param src  Text to encode.
 * @param dst  Buffer for the encoded text, null-terminated.
 * @param cap  Size of @p dst in bytes.
 * @return True if it fit, false if @p dst was too small.
 */
bool url_encode(const char* src, char* dst, size_t cap) {
    static const char kHex[] = "0123456789ABCDEF";
    size_t n = 0;
    for (const char* p = src; *p != '\0'; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (unreserved) {
            if (n + 1 >= cap) {
                return false;
            }
            dst[n++] = static_cast<char>(c);
        } else {
            if (n + 3 >= cap) {
                return false;
            }
            dst[n++] = '%';
            dst[n++] = kHex[c >> 4];    // high nibble
            dst[n++] = kHex[c & 0x0F];  // low nibble
        }
    }
    dst[n] = '\0';
    return true;
}

}  // namespace

/**
 * @brief Stores the client and configuration. No network traffic until fetch().
 */
OpenSkyFetcher::OpenSkyFetcher(HttpClient& http, const OpenSkyConfig& config)
    : http_(http), config_(config) {
    response_[0] = '\0';
    url_[0] = '\0';
    form_[0] = '\0';
}

/**
 * @brief Makes sure a usable token is cached, requesting a new one if needed.
 *
 * A token is reused until kTokenSkewMs before it expires. `now_ms - token_obtained_ms_` is
 * unsigned subtraction, so the check stays correct when the millisecond clock wraps.
 *
 * @param now_ms  Current time.
 * @return True if token_ holds a token that is valid now.
 */
bool OpenSkyFetcher::ensure_token(uint32_t now_ms) {
    if (has_token_ && (now_ms - token_obtained_ms_) < token_lifetime_ms_) {
        return true;
    }
    return request_token(now_ms);
}

/**
 * @brief Exchanges the client ID and secret for an access token (OAuth client-credentials).
 *
 * On success caches the token and works out how long it stays usable. On failure the previous
 * token state is left cleared (has_token_ false).
 *
 * @param now_ms  Current time, recorded as when the token was obtained.
 * @return True if a token was obtained.
 */
bool OpenSkyFetcher::request_token(uint32_t now_ms) {
    has_token_ = false;

    char id[kEncodedFieldSize];
    char secret[kEncodedFieldSize];
    if (!url_encode(config_.client_id, id, sizeof(id)) ||
        !url_encode(config_.client_secret, secret, sizeof(secret))) {
        return false;  // credentials too long to send
    }
    const int len = snprintf(form_, sizeof(form_), opensky_cfg::kTokenFormFmt, id, secret);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(form_)) {
        return false;
    }

    const HttpRequest request{HttpMethod::kPostForm, opensky_cfg::kTokenUrl, nullptr, form_};
    HttpResponse response{};
    if (!http_.send(request, response_, sizeof(response_), &response)) {
        return false;  // no network
    }
    if (response.status != 200 || response.truncated) {
        return false;  // credentials refused, or an unusable reply
    }

    JsonDocument doc;
    if (deserializeJson(doc, response_, response.body_len)) {
        return false;
    }
    const char* token = doc["access_token"].as<const char*>();  // nullptr if missing
    if (token == nullptr || token[0] == '\0' || strlen(token) >= sizeof(token_)) {
        return false;
    }
    memcpy(token_, token, strlen(token) + 1);  // +1 copies the terminator

    uint32_t lifetime_s = doc["expires_in"] | opensky_cfg::kDefaultTokenLifetimeS;
    if (lifetime_s > kMaxTokenLifetimeS) {
        lifetime_s = kMaxTokenLifetimeS;
    }
    const uint32_t lifetime_ms = lifetime_s * kMsPerSecond;
    // Renew a little early so a request never goes out with a token about to expire.
    token_lifetime_ms_ = (lifetime_ms > opensky_cfg::kTokenSkewMs) ? lifetime_ms - opensky_cfg::kTokenSkewMs : 0;
    token_obtained_ms_ = now_ms;
    has_token_ = true;
    return true;
}

/**
 * @brief Sends the states query for the box around the observer, with the cached token.
 *
 * @param status    Receives the HTTP status.
 * @param body_len  Receives the length of the body now in response_.
 * @return True if a complete response was received (any status). False on no network, a body
 *         cut off by the buffer limit, or a URL too long for its buffer.
 */
bool OpenSkyFetcher::query_states(int* status, size_t* body_len) {
    const GeoBox box = geo::box_around(config_.observer, config_.radius_km);
    const int len = snprintf(url_, sizeof(url_), opensky_cfg::kStatesUrlFmt, opensky_cfg::kBaseUrl,
                             box.lat_min_deg, box.lat_max_deg, box.lon_min_deg, box.lon_max_deg);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(url_)) {
        return false;
    }

    const HttpRequest request{HttpMethod::kGet, url_, token_, nullptr};
    HttpResponse response{};
    if (!http_.send(request, response_, sizeof(response_), &response)) {
        return false;
    }
    if (response.truncated) {
        return false;  // half a JSON document is worse than none
    }
    *status = response.status;
    *body_len = response.body_len;
    return true;
}

/**
 * @brief Token, query, parse, radius filter. See opensky_fetcher.h.
 *
 * Two attempts at most: if the first query is answered 401, the cached token is dropped and
 * the loop goes round once more with a fresh one.
 */
bool OpenSkyFetcher::fetch(uint32_t now_ms, Flight* out, size_t max_flights, size_t* count) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (!ensure_token(now_ms)) {
            return false;
        }

        int status = 0;
        size_t body_len = 0;
        if (!query_states(&status, &body_len)) {
            return false;
        }
        if (status == 401) {
            has_token_ = false;  // rejected: the next pass requests a new token
            continue;
        }
        if (status != 200) {
            return false;
        }

        size_t parsed = 0;
        if (!try_parse_opensky_states(response_, body_len, out, max_flights, &parsed)) {
            return false;
        }

        // The search box is square, so its corners reach past the radius; trim to the circle.
        // Flights with an unknown position have a NaN distance, and fail the comparison.
        size_t kept = 0;
        for (size_t i = 0; i < parsed; ++i) {
            const GeoPoint position{out[i].latitude_deg, out[i].longitude_deg};
            if (geo::distance_km(config_.observer, position) <= config_.radius_km) {
                out[kept++] = out[i];  // safe when kept == i: copying onto itself
            }
        }
        *count = kept;
        return true;
    }
    return false;  // two 401s in a row: the credentials are being rejected
}
