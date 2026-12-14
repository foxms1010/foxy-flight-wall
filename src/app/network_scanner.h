// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file network_scanner.h
 * @brief Looks for Wi-Fi networks in range, without blocking the screen.
 */
#pragma once

#include <cstddef>  // size_t

#include "app/settings.h"

/** Networks found by a scan. */
struct ScanList {
    static constexpr size_t kMax = 12;              ///< Most names kept.
    size_t count;                                   ///< Names found.
    char names[kMax][settings_cfg::kNameSize];      ///< Each network once.
};

/** One implementation per platform. */
class NetworkScanner {
public:
    virtual ~NetworkScanner() = default;

    /** Starts a scan and returns at once. */
    virtual void start_scan() = 0;

    /**
     * @brief Collects the scan's result.
     *
     * @param out  Receives the networks when this returns true.
     * @return True once the last scan has finished.
     */
    virtual bool scan_result(ScanList* out) = 0;
};
