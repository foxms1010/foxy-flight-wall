// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file cyd_http_client.cpp
 * @brief Wi-Fi connection, clock sync and HTTPS requests for the CYD. See cyd_http_client.h.
 */
#include "platform/cyd/cyd_http_client.h"

#include <Arduino.h>  // Serial, millis(), delay(), String
#include <HTTPClient.h>
#include <WiFi.h>

#include <cstring>  // strlen
#include <ctime>    // configTime, time

#include "platform/cyd/platform_config.h"
#include "platform/cyd/root_certs.h"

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
 * @brief Stores the Wi-Fi credentials. Nothing is started until the first send().
 */
CydHttpClient::CydHttpClient(const char* ssid, const char* password) : ssid_(ssid), password_(password) {}

/**
 * @brief Connects to Wi-Fi, blocking until connected or kWifiConnectTimeoutMs passes.
 *
 * @return True if connected.
 */
bool CydHttpClient::connect_wifi() {
    Serial.println("Wi-Fi: connecting...");
    WiFi.persistent(false);  // don't write credentials to flash on every attempt
    WiFi.mode(WIFI_STA);     // station mode: join an existing network, don't create one
    WiFi.disconnect(true);   // clear any half-finished earlier attempt
    delay(100);
    WiFi.begin(ssid_, password_);

    const uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - started >= platform_cfg::kWifiConnectTimeoutMs) {
            Serial.printf("Wi-Fi: timed out, status %d: %s\n", static_cast<int>(WiFi.status()),
                          describe_wifi_status(WiFi.status()));
            report_wifi_scan(ssid_);
            WiFi.disconnect();
            return false;
        }
        delay(platform_cfg::kWifiPollMs);  // yields to other tasks while waiting
    }
    Serial.println("Wi-Fi: connected");
    return true;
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
bool CydHttpClient::sync_clock() {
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
bool CydHttpClient::ensure_network() {
    if (!certificate_set_) {
        tls_.setCACert(root_certs::kIsrgRootX1Pem);  // verify servers against this root only
        certificate_set_ = true;
    }
    if (WiFi.status() != WL_CONNECTED && !connect_wifi()) {
        return false;
    }
    if (!clock_set_ && !sync_clock()) {
        return false;
    }
    clock_set_ = true;
    return true;
}

/**
 * @brief Sends one request and reads the whole response into @p body. See http_client.h.
 */
bool CydHttpClient::send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) {
    if (!ensure_network()) {
        return false;
    }

    HTTPClient http;
    if (!http.begin(tls_, request.url)) {
        Serial.println("HTTP: bad URL");
        return false;
    }
    http.setConnectTimeout(platform_cfg::kHttpTimeoutMs);
    http.setTimeout(platform_cfg::kHttpTimeoutMs);
    http.setReuse(false);  // one request per connection: simplest, and the server may close anyway
    http.setUserAgent(platform_cfg::kHttpUserAgent);
    if (request.bearer_token != nullptr) {
        http.addHeader("Authorization", String("Bearer ") + request.bearer_token);
    }

    int status;
    if (request.method == HttpMethod::kPostForm) {
        http.addHeader("Content-Type", "application/x-www-form-urlencoded");
        const char* form = (request.form_body != nullptr) ? request.form_body : "";
        status = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(form)), strlen(form));
    } else {
        status = http.GET();
    }

    if (status <= 0) {
        // Not an HTTP status: the request itself failed (DNS, TCP, TLS, timeout).
        char tls_error[kTlsErrorTextSize] = "";
        tls_.lastError(tls_error, sizeof(tls_error));
        Serial.printf("HTTP: request failed: %s %s\n", HTTPClient::errorToString(status).c_str(), tls_error);
        http.end();
        return false;
    }

    BufferStream stream(body, body_cap);
    const int written = http.writeToStream(&stream);  // decodes chunked bodies too
    http.end();
    if (written < 0) {
        Serial.printf("HTTP: reading the response failed: %s\n", HTTPClient::errorToString(written).c_str());
        return false;
    }

    response->status = status;
    response->body_len = stream.length();
    response->truncated = stream.truncated();
    return true;
}
