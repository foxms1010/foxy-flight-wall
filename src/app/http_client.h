// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file http_client.h
 * @brief The one network capability the app needs: send an HTTPS request, get a response.
 *
 * An interface, so the app logic that builds requests and reads responses (OAuth, URLs, JSON)
 * is testable without a network. The CYD implements it with Wi-Fi and TLS; tests use a fake
 * that returns saved responses.
 *
 * Calls block until the response arrives, which can take seconds on the CYD. Callers that must
 * stay responsive (the UI) run them in a background task; see flight_source.h.
 */
#pragma once

#include <cstddef>  // size_t

/** Kinds of request the app makes. */
enum class HttpMethod {
    kGet,       ///< Plain GET.
    kPostForm,  ///< POST with an application/x-www-form-urlencoded body (used for OAuth tokens).
};

/** One request. Pointers only need to stay valid for the duration of HttpClient::send(). */
struct HttpRequest {
    HttpMethod method;          ///< GET or form POST.
    const char* url;            ///< Full https:// URL, including any query string.
    const char* bearer_token;   ///< Sent as "Authorization: Bearer <token>". nullptr for none.
    const char* form_body;      ///< Already URL-encoded form body for kPostForm. nullptr for GET.
};

/** What came back, when a response was received at all. */
struct HttpResponse {
    int status;       ///< HTTP status code (200, 401, 503, ...).
    size_t body_len;  ///< Bytes written to the caller's buffer, not counting the terminator.
    bool truncated;   ///< True if the body was longer than the buffer and got cut off.
};

/** Sends HTTP requests. One implementation per platform. */
class HttpClient {
public:
    virtual ~HttpClient() = default;

    /**
     * @brief Sends @p request and waits for the response.
     *
     * Follows no redirects. Redirects and TLS details are up to the implementation, which
     * should fail the request rather than skip certificate checks silently.
     *
     * @param request   What to send.
     * @param body      Buffer that receives the response body, always null-terminated.
     * @param body_cap  Size of @p body in bytes, including room for the terminator.
     * @param response  Receives the status and body length when this returns true.
     * @return True if a response was received (even one with an error status such as 401 or
     *         503). False if the request could not be completed at all (no network, DNS or TLS
     *         failure, timeout).
     */
    virtual bool send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) = 0;
};
