// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file fake_http_client.h
 * @brief A scripted HttpClient for tests: returns queued responses and records what was sent.
 *
 * Header-only. Test code only; never linked into the simulator or the device.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstring>  // strncpy, strlen, memcpy

#include "app/http_client.h"

/**
 * @brief Answers requests from a queue the test fills, and keeps a copy of every request.
 *
 * Each send() consumes the next queued answer, in order. If the queue is empty, send() fails
 * like a dead network, so a test that makes an unexpected request can't hang or pass by luck.
 * Body pointers given to enqueue() must stay valid until the response is consumed.
 */
class FakeHttpClient : public HttpClient {
public:
    /** Most answers that can be queued, and most requests that are recorded. */
    static constexpr size_t kMaxEntries = 8;

    /** Text fields in a recorded request are cut to this many characters. */
    static constexpr size_t kFieldSize = 512;

    /** A copy of one request the client received. */
    struct Recorded {
        HttpMethod method;
        char url[kFieldSize];
        char bearer[kFieldSize];  ///< Empty if the request had no bearer token.
        char form[kFieldSize];    ///< Empty if the request had no form body.
    };

    /**
     * @brief Queues a response for the next request that has no answer yet.
     *
     * @param status     HTTP status to return.
     * @param body       Response body text. Must stay valid until it is consumed.
     * @param truncated  Reported as HttpResponse::truncated.
     */
    void enqueue(int status, const char* body, bool truncated = false) {
        if (queued_ < kMaxEntries) {
            answers_[queued_++] = Answer{true, status, body, truncated};
        }
    }

    /** Queues a failure to get any response (no network, timeout). */
    void enqueue_transport_failure() {
        if (queued_ < kMaxEntries) {
            answers_[queued_++] = Answer{false, 0, "", false};
        }
    }

    /** @return Number of requests received so far. */
    size_t request_count() const { return recorded_count_; }

    /**
     * @param i  Request number, from 0 (the first one sent).
     * @return The i-th request received.
     */
    const Recorded& request(size_t i) const { return recorded_[i]; }

    bool send(const HttpRequest& request, char* body, size_t body_cap, HttpResponse* response) override {
        record(request);
        if (next_answer_ >= queued_) {
            return false;  // nothing queued: behave like a dead network
        }
        const Answer& answer = answers_[next_answer_++];
        if (!answer.transport_ok) {
            return false;
        }
        const size_t full_len = strlen(answer.body);
        size_t len = full_len;
        bool truncated = answer.truncated;
        if (len > body_cap - 1) {
            len = body_cap - 1;  // the real client would cut the body here too
            truncated = true;
        }
        memcpy(body, answer.body, len);
        body[len] = '\0';
        response->status = answer.status;
        response->body_len = len;
        response->truncated = truncated;
        return true;
    }

private:
    /** One queued answer. */
    struct Answer {
        bool transport_ok;
        int status;
        const char* body;
        bool truncated;
    };

    /** Stores a copy of @p request so the test can inspect it later. */
    void record(const HttpRequest& request) {
        if (recorded_count_ >= kMaxEntries) {
            return;
        }
        Recorded& r = recorded_[recorded_count_++];
        r.method = request.method;
        copy_field(r.url, request.url);
        copy_field(r.bearer, request.bearer_token);
        copy_field(r.form, request.form_body);
    }

    /** Copies @p src into @p dst, cut to fit, treating nullptr as empty. */
    static void copy_field(char* dst, const char* src) {
        if (src == nullptr) {
            dst[0] = '\0';
            return;
        }
        strncpy(dst, src, kFieldSize - 1);
        dst[kFieldSize - 1] = '\0';
    }

    Answer answers_[kMaxEntries] = {};
    size_t queued_ = 0;
    size_t next_answer_ = 0;
    Recorded recorded_[kMaxEntries] = {};
    size_t recorded_count_ = 0;
};
