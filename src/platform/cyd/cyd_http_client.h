// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file cyd_http_client.h
 * @brief HttpClient for the CYD: Wi-Fi, a clock set from the internet, and verified HTTPS.
 */
#pragma once

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <cstddef>  // size_t

#include "app/http_client.h"

/**
 * @brief Sends HTTPS requests over Wi-Fi using the ESP32's Arduino networking stack.
 *
 * Brings the network up lazily: the first send() connects to Wi-Fi and sets the clock; later
 * sends reuse that, reconnecting if Wi-Fi has dropped. Every request is checked against the
 * root certificate in root_certs.h; there is no insecure mode.
 *
 * The TLS connection is kept open between requests. A handshake can take over ten seconds on
 * the ESP32 (certificate signatures are checked in software), so consecutive requests to the
 * same server, such as several route lookups in a row, share one. A request to a different
 * server closes it first. If the server dropped an idle connection, the request is retried
 * once on a fresh one.
 *
 * send() blocks, for up to tens of seconds when Wi-Fi is down. Call it only from a background
 * task (see BackgroundFlightSource), never from the UI loop.
 */
class CydHttpClient : public HttpClient {
public:
    /**
     * @param ssid      Wi-Fi network name. Must stay valid for the client's lifetime.
     * @param password  Wi-Fi password. Must stay valid for the client's lifetime.
     *
     * Touches no hardware, so it is safe to construct before Arduino has started.
     */
    CydHttpClient(const char* ssid, const char* password);

    /** @copydoc HttpClient::send */
    bool send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) override;

private:
    bool ensure_network();
    bool connect_wifi();
    bool sync_clock();
    bool attempt(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response,
                 bool* transport_failed);
    void drop_connection();

    const char* ssid_;           ///< Wi-Fi network name.
    const char* password_;       ///< Wi-Fi password.
    WiFiClientSecure tls_;       ///< The TLS connection, kept open between requests to the same host.
    HTTPClient http_;            ///< Must outlive single requests: its destructor would close tls_.
    bool certificate_set_ = false;  ///< True once the root certificate has been given to tls_.
    bool clock_set_ = false;        ///< True once the clock has been set from the time server.
};
