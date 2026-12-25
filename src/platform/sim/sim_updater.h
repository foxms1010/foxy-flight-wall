// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file sim_updater.h @brief Stands in for a board's updater so the Update page can be seen. */
#pragma once

#include <cstdio>  // snprintf

#include "app/firmware_updater.h"

class SimUpdater : public FirmwareUpdater {
public:
    void start() override {}
    void stop() override {}

    /** @return Made-up values; nothing is served. */
    UpdateStatus status() override {
        UpdateStatus out{};
        out.state = UpdateState::kReady;
        snprintf(out.address, sizeof(out.address), "%s", "192.168.1.50");
        snprintf(out.code, sizeof(out.code), "%s", "1234");
        snprintf(out.version, sizeof(out.version), "%s", "sim");
        return out;
    }
};
