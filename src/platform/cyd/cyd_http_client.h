// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file cyd_http_client.h
 * @brief HttpClient for the CYD: Wi-Fi, a clock set from the internet, and verified HTTPS.
 */
#pragma once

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

    const char* ssid_;           ///< Wi-Fi network name.
    const char* password_;       ///< Wi-Fi password.
    WiFiClientSecure tls_;       ///< TLS connection reused by each request.
    bool certificate_set_ = false;  ///< True once the root certificate has been given to tls_.
    bool clock_set_ = false;        ///< True once the clock has been set from the time server.
};
