// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file esp32_http_client.cpp
 * @brief Wi-Fi connection, clock sync and HTTPS requests for the ESP32. See esp32_http_client.h.
 */
#include "platform/esp32/esp32_http_client.h"

#include <Arduino.h>  // Serial, millis(), delay(), String
#include <HTTPClient.h>
#include <WiFi.h>

#include <cstdio>   // snprintf
#include <cstring>  // strlen
#include <ctime>    // configTime, time

#include "platform/esp32/esp32_config.h"
#include "platform/esp32/root_certs.h"

namespace {

/** Size of the buffer that receives a TLS error description. */
constexpr size_t kTlsErrorTextSize = 100;

/**
 * @brief A Stream that stores what is written to it in a fixed buffer.
 *
 * HTTPClient::writeToStream() decodes the response body (including chunked transfer
 * encoding) and writes it here, so no heap-allocated String is needed. Bytes that don't fit
 * are dropped and remembered in truncated(); write() still reports them as accepted, because
 * HTTPClient treats a short write as an error and would abort.
 */
class BufferStream : public Stream {
public:
    /**
     * @param buffer    Where the text goes. Always null-terminated.
     * @param capacity  Size of @p buffer in bytes, including the terminator.
     */
    BufferStream(char* buffer, size_t capacity) : buffer_(buffer), capacity_(capacity) {
        buffer_[0] = '\0';
    }

    size_t write(uint8_t byte) override { return write(&byte, 1); }

    size_t write(const uint8_t* data, size_t size) override {
        const size_t room = capacity_ - 1 - length_;  // keep one byte for the terminator
        const size_t take = (size < room) ? size : room;
        memcpy(buffer_ + length_, data, take);
        length_ += take;
        buffer_[length_] = '\0';
        if (take < size) {
            truncated_ = true;
        }
        return size;  // pretend everything was taken; see the class comment
    }

    // This stream is write-only; the read side of Stream reports "no data".
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }

    size_t length() const { return length_; }
    bool truncated() const { return truncated_; }

private:
    char* buffer_;
    size_t capacity_;
    size_t length_ = 0;
    bool truncated_ = false;
};


/**
 * @brief Explains a Wi-Fi status code in plain words.
 *
 * @param status  Value of WiFi.status().
 * @return A short description with the most likely cause.
 */
const char* describe_wifi_status(wl_status_t status) {
    switch (status) {
        case WL_NO_SSID_AVAIL:
            return "network not found (wrong name, out of range, or only on 5 GHz)";
        case WL_CONNECT_FAILED:
            return "connection refused (wrong password, or an unsupported security mode)";
        case WL_CONNECTION_LOST:
            return "connection lost";
        case WL_DISCONNECTED:
            return "not connected (wrong password, router rejected the device, or still trying)";
        case WL_IDLE_STATUS:
            return "idle (no connection attempt result yet)";
        default:
            return "unknown";
    }
}

/**
 * @brief Scans for Wi-Fi networks and reports whether the configured one is visible.
 *
 * Tells apart "the ESP32 can't see the network at all" (wrong name, out of range, 5 GHz-only)
 * from "it sees it but can't join" (password or security). Only the configured network is
 * reported; neighbors' names are not printed.
 *
 * @param ssid  Network name from secrets.h.
 */
void report_wifi_scan(const char* ssid) {
    const int found = WiFi.scanNetworks();  // blocks for a few seconds
    if (found < 0) {  // an error code, not a count: nothing can be said about the network
        Serial.printf("Wi-Fi: the scan failed (code %d), so it is unknown whether your network is in range\n", found);
        return;
    }
    Serial.printf("Wi-Fi: scan sees %d networks on 2.4 GHz\n", found);
    for (int i = 0; i < found; ++i) {
        if (WiFi.SSID(i) == ssid) {
            Serial.printf("Wi-Fi: your network is visible: channel %d, signal %d dBm, %s\n", WiFi.channel(i),
                          WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "OPEN" : "secured");
            WiFi.scanDelete();
            return;
        }
    }
    Serial.println("Wi-Fi: your network name is NOT among them (check spelling and case; the ESP32 can't see 5 GHz)");
    WiFi.scanDelete();
}

}  // namespace

/**
 * @brief Takes a new list of networks. The next request connects. See esp32_http_client.h.
 */
void Esp32HttpClient::set_networks(const NetworkEntry* networks, size_t count) {
    networks_ = networks;
    network_count_ = count;
    chosen_ = -1;
    failed_ = 0;
    link_ = LinkState::kConnecting;
    if (connected_ >= 0) {
        drop_connection();
        WiFi.disconnect();
        connected_ = -1;
    }
}

/**
 * @brief Lists the networks in range. See esp32_http_client.h.
 */
void Esp32HttpClient::scan(ScanList* out) {
    out->count = 0;
    WiFi.mode(WIFI_STA);
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect();  // a join still being attempted would make the scan fail
        delay(100);
    }
    const int found = WiFi.scanNetworks();  // blocks for a few seconds
    if (found < 0) {
        Serial.printf("Wi-Fi: the scan failed (code %d)\n", found);
    }
    for (int i = 0; i < found && out->count < ScanList::kMax; ++i) {
        const String name = WiFi.SSID(i);
        bool listed = name.length() == 0;  // hidden networks have no name to show
        for (size_t j = 0; j < out->count; ++j) {
            listed = listed || name == out->names[j];  // several access points share a name
        }
        if (!listed) {
            snprintf(out->names[out->count++], sizeof(out->names[0]), "%s", name.c_str());
        }
    }
    WiFi.scanDelete();
}

/**
 * @brief Switches network. The next request connects. See esp32_http_client.h.
 */
void Esp32HttpClient::select_network(int index) {
    if (index >= static_cast<int>(network_count_)) {
        index = -1;
    }
    if (index == chosen_) {
        return;
    }
    chosen_ = index;
    if (index >= 0 && connected_ >= 0 && connected_ != index) {
        drop_connection();
        WiFi.disconnect();
        connected_ = -1;
        link_ = LinkState::kConnecting;
    }
    if (index >= 0 && connected_ != index) {  // a fresh pick: forget its earlier failure
        failed_ &= ~(1u << index);
        link_ = LinkState::kConnecting;
    }
}

/**
 * @brief Reports kDown as soon as Wi-Fi drops, not only at the next request. See the header.
 */
LinkState Esp32HttpClient::link_state() const {
    const LinkState state = link_;
    return (state == LinkState::kUp && WiFi.status() != WL_CONNECTED) ? LinkState::kDown : state;
}

/**
 * @brief Joins one network, blocking until connected or kWifiConnectTimeoutMs passes.
 *
 * @param index  Position in the list.
 * @return True if connected.
 */
bool Esp32HttpClient::join(size_t index) {
    const NetworkEntry& network = networks_[index];
    Serial.printf("Wi-Fi: connecting to saved network %u...\n", static_cast<unsigned>(index + 1));
    WiFi.persistent(false);  // don't write credentials to flash on every attempt
    WiFi.mode(WIFI_STA);     // station mode: join an existing network, don't create one
    WiFi.disconnect(true);   // clear any half-finished earlier attempt
    delay(100);
    WiFi.begin(network.name, network.password);

    const uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - started >= platform_cfg::kWifiConnectTimeoutMs) {
            Serial.printf("Wi-Fi: timed out, status %d: %s\n", static_cast<int>(WiFi.status()),
                          describe_wifi_status(WiFi.status()));
            WiFi.disconnect();  // stop trying first: a scan fails while a join is in progress
            delay(100);
            report_wifi_scan(network.name);
            failed_ |= 1u << index;
            return false;
        }
        delay(platform_cfg::kWifiPollMs);  // yields to other tasks while waiting
    }
    connected_ = static_cast<int>(index);
    failed_ &= ~(1u << index);
    link_ = LinkState::kUp;
    Serial.println("Wi-Fi: connected");
    return true;
}

/**
 * @brief Joins the chosen network, or else a saved one that is in range.
 *
 * With several saved and none chosen, a scan picks the first saved one that can be seen; if
 * none is seen (hidden networks don't show), each is tried in turn.
 *
 * @return True if connected.
 */
bool Esp32HttpClient::connect_wifi() {
    connected_ = -1;
    if (network_count_ == 0) {
        Serial.println("Wi-Fi: no saved networks");
        return false;
    }
    if (chosen_ >= 0) {
        return join(static_cast<size_t>(chosen_));
    }
    if (network_count_ > 1) {
        WiFi.mode(WIFI_STA);
        const int found = WiFi.scanNetworks();  // blocks for a few seconds
        for (size_t i = 0; i < network_count_; ++i) {
            for (int j = 0; j < found; ++j) {
                if (WiFi.SSID(j) == networks_[i].name) {
                    WiFi.scanDelete();
                    return join(i);
                }
            }
        }
        WiFi.scanDelete();
    }
    for (size_t i = 0; i < network_count_; ++i) {
        if (join(i)) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Sets the system clock from an internet time server.
 *
 * Needed before any HTTPS request: certificates are only valid between two dates, and the ESP32
 * powers up believing it is 1970. Blocks until the clock reads a sane time or
 * kNtpSyncTimeoutMs passes.
 *
 * @return True if the clock is set.
 */
bool Esp32HttpClient::sync_clock() {
    Serial.println("Clock: syncing...");
    configTime(0, 0, platform_cfg::kNtpServer);  // UTC; no daylight-saving offset needed for certificates

    const uint32_t started = millis();
    while (time(nullptr) < platform_cfg::kMinValidEpochS) {
        if (millis() - started >= platform_cfg::kNtpSyncTimeoutMs) {
            Serial.println("Clock: timed out waiting for the time server");
            return false;
        }
        delay(platform_cfg::kWifiPollMs);
    }
    Serial.println("Clock: set");
    return true;
}

/**
 * @brief Gets the network ready for a request: certificate loaded, Wi-Fi up, clock set.
 *
 * @return True if everything is ready.
 */
bool Esp32HttpClient::ensure_network() {
    if (!certificate_set_) {
        tls_.setCACert(root_certs::kTrustedRootsPem);  // verify servers against these roots only
        certificate_set_ = true;
    }
    if (WiFi.status() != WL_CONNECTED && !connect_wifi()) {
        link_ = LinkState::kDown;  // later retries don't go back to "connecting"
        return false;
    }
    link_ = LinkState::kUp;  // also when Wi-Fi reconnected by itself
    if (!clock_set_ && !sync_clock()) {
        return false;
    }
    clock_set_ = true;
    return true;
}

/**
 * @brief Closes the TLS connection, so the next request starts a fresh one.
 *
 * Used after a failure, and before a retry, so a half-broken connection is never reused.
 */
void Esp32HttpClient::drop_connection() {
    tls_.stop();
    http_.end();
}

/**
 * @brief Makes one try at a request on the current (possibly already open) connection.
 *
 * @param request           What to send.
 * @param body              Receives the response body.
 * @param body_cap          Size of @p body.
 * @param response          Receives the status and body length on success.
 * @param transport_failed  Set to true if the request itself failed (no response was received),
 *                          false if a response arrived, whatever its status.
 * @return True if a complete response was received.
 */
bool Esp32HttpClient::attempt(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response,
                            bool* transport_failed) {
    *transport_failed = true;
    const uint32_t started_ms = millis();  // for the timing line below
    const char* method_name = (request.method == HttpMethod::kPostForm) ? "POST" : "GET";

    // begin() on a persistent HTTPClient: if the host differs from the last request, the library
    // closes the old connection itself; if it is the same and still open, the next call reuses it.
    if (!http_.begin(tls_, request.url)) {
        Serial.println("HTTP: bad URL");
        return false;
    }
    http_.setConnectTimeout(platform_cfg::kHttpTimeoutMs);
    http_.setTimeout(platform_cfg::kHttpTimeoutMs);
    http_.setReuse(true);  // keep-alive: leave the connection open for the next request
    http_.setUserAgent(platform_cfg::kHttpUserAgent);
    if (request.bearer_token != nullptr) {
        http_.addHeader("Authorization", String("Bearer ") + request.bearer_token);
    }

    int status;
    if (request.method == HttpMethod::kPostForm) {
        http_.addHeader("Content-Type", "application/x-www-form-urlencoded");
        const char* form = (request.form_body != nullptr) ? request.form_body : "";
        status = http_.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(form)), strlen(form));
    } else {
        status = http_.GET();
    }

    if (status <= 0) {
        // Not an HTTP status: the request itself failed (DNS, TCP, TLS, timeout).
        char tls_error[kTlsErrorTextSize] = "";
        tls_.lastError(tls_error, sizeof(tls_error));
        Serial.printf("HTTP: %s failed after %u ms: %s %s\n", method_name,
                      static_cast<unsigned>(millis() - started_ms), HTTPClient::errorToString(status).c_str(),
                      tls_error);
        drop_connection();
        return false;
    }

    BufferStream stream(body, body_cap);
    const int written = http_.writeToStream(&stream);  // decodes chunked bodies too
    if (written < 0) {
        Serial.printf("HTTP: reading the response failed: %s\n", HTTPClient::errorToString(written).c_str());
        drop_connection();
        return false;
    }
    http_.end();  // clears this request's headers; keeps the connection open if the server allows it

    // Timing only: the URL is not printed, because it can contain your coordinates.
    Serial.printf("HTTP: %s -> %d in %u ms (%u bytes)\n", method_name, status,
                  static_cast<unsigned>(millis() - started_ms), static_cast<unsigned>(stream.length()));
    response->status = status;
    response->body_len = stream.length();
    response->truncated = stream.truncated();
    *transport_failed = false;
    return true;
}

/**
 * @brief Sends one request and reads the whole response into @p body. See http_client.h.
 *
 * If a connection was already open and the request fails at the transport level, the server
 * probably dropped it while it sat idle. That is retried once on a fresh connection, so an
 * idle timeout doesn't turn into a failed lookup.
 */
bool Esp32HttpClient::send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) {
    if (!ensure_network()) {
        return false;
    }

    const bool had_open_connection = http_.connected();
    bool transport_failed = false;
    if (attempt(request, body, body_cap, response, &transport_failed)) {
        return true;
    }
    if (had_open_connection && transport_failed) {
        Serial.println("HTTP: stale connection, retrying on a fresh one");
        drop_connection();
        return attempt(request, body, body_cap, response, &transport_failed);
    }
    return false;
}
