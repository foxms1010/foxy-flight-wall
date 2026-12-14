// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file fake_network_scanner.h
 * @brief A NetworkScanner whose result the test (or the simulator) sets.
 */
#pragma once

#include <cstdio>  // snprintf
#include <initializer_list>

#include "app/network_scanner.h"

/** Counts scans and returns what finish() was given. */
class FakeNetworkScanner : public NetworkScanner {
public:
    int started = 0;  ///< Calls to start_scan().

    void start_scan() override {
        ++started;
        done_ = false;
    }

    /** @param names  Networks "found" by the running scan. */
    void finish(std::initializer_list<const char*> names) {
        list_.count = 0;
        for (const char* name : names) {
            if (list_.count < ScanList::kMax) {
                snprintf(list_.names[list_.count++], sizeof(list_.names[0]), "%s", name);
            }
        }
        done_ = true;
    }

    bool scan_result(ScanList* out) override {
        if (done_) {
            *out = list_;
        }
        return done_;
    }

private:
    ScanList list_{};
    bool done_ = false;
};
