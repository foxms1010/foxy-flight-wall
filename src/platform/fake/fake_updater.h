// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file fake_updater.h @brief A FirmwareUpdater for tests: records calls, reports what it is told. */
#pragma once

#include "app/firmware_updater.h"

class FakeUpdater : public FirmwareUpdater {
public:
    int starts = 0;         ///< Times start() was called.
    int stops = 0;          ///< Times stop() was called.
    UpdateStatus next{};    ///< What status() reports.

    void start() override { ++starts; }
    void stop() override { ++stops; }
    UpdateStatus status() override { return next; }
};
