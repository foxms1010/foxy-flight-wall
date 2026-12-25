// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file esp32_http_client.h
 * @brief HttpClient for the ESP32: Wi-Fi, a clock set from the internet, and verified HTTPS.
 */
#pragma once

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <atomic>
#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/address_book.h"
#include "app/flight_source.h"
#include "app/http_client.h"
#include "app/network_scanner.h"

/**
 * @brief Sends HTTPS requests over Wi-Fi using the ESP32's Arduino networking stack.
 *
 * Brings the network up lazily: the first send() connects to Wi-Fi and sets the clock; later
 * sends reuse that, reconnecting if Wi-Fi has dropped. Every request is checked against the
 * root certificates in root_certs.h; there is no insecure mode.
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
class Esp32HttpClient : public HttpClient {
public:
    /** Touches no hardware, so it is safe to construct before Arduino has started. */
    Esp32HttpClient() = default;

    /**
     * @brief Sets the networks that may be joined, and drops the connection. Call from the same
     *        thread as send().
     *
     * @param networks  Must stay valid until the next call.
     * @param count     Number of them.
     */
    void set_networks(const NetworkEntry* networks, size_t count);

    /**
     * @brief Looks for networks in range. Blocks for a few seconds; same thread as send().
     *
     * @param out  Receives each visible name once.
     */
    void scan(ScanList* out);

    /**
     * @brief Chooses which network to use. Call from the same thread as send().
     *
     * @param index  Position in the list, or -1 to join whichever saved one is in range.
     */
    void select_network(int index);

    /** @return Position of the network joined, or -1 when not connected. Safe from any thread. */
    int connected_network() const { return connected_; }

    /** @return State of the Wi-Fi connection. Safe from any thread. */
    LinkState link_state() const;

    /** @return True if the last attempt to join network @p index failed. Safe from any thread. */
    bool network_failed(int index) const { return index >= 0 && (failed_ & (1u << index)) != 0; }

    /** @copydoc HttpClient::send */
    bool send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) override;

private:
    bool ensure_network();
    bool connect_wifi();
    bool join(size_t index);
    bool sync_clock();
    bool attempt(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response,
                 bool* transport_failed);
    void drop_connection();

    const NetworkEntry* networks_ = nullptr;  ///< Networks that may be joined.
    size_t network_count_ = 0;                ///< How many.
    int chosen_ = -1;                  ///< The one to use, or -1 for any.
    std::atomic<int> connected_{-1};   ///< The one joined, read by the UI thread.
    std::atomic<LinkState> link_{LinkState::kConnecting};  ///< Read by the UI thread.
    std::atomic<uint32_t> failed_{0};  ///< One bit per network whose last join failed.
    WiFiClientSecure tls_;       ///< The TLS connection, kept open between requests to the same host.
    HTTPClient http_;            ///< Must outlive single requests: its destructor would close tls_.
    bool certificate_set_ = false;  ///< True once the root certificates have been given to tls_.
    bool clock_set_ = false;        ///< True once the clock has been set from the time server.
};
