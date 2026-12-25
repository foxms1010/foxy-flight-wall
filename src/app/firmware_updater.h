// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file firmware_updater.h
 * @brief Installing a new firmware over Wi-Fi: the board serves an upload page while asked to.
 */
#pragma once

#include <cstdint>  // uint32_t

/** How an update is going. */
enum class UpdateState {
    kNoNetwork,   ///< Not on Wi-Fi, so there is no page to open.
    kReady,       ///< Waiting for a file.
    kReceiving,   ///< A file is arriving.
    kRestarting,  ///< Installed; about to restart into it.
    kFailed,      ///< The last upload was refused or broke off; another may be tried.
    kLocked,      ///< Too many wrong codes; reopen the screen to try again.
};

/** What the Update screen shows. */
struct UpdateStatus {
    UpdateState state;
    char address[24];      ///< The board's IP address, or "".
    char code[5];          ///< The four digits the page asks for.
    char version[9];       ///< Identifies the firmware running now.
    uint32_t received_kb;  ///< Size so far while receiving.
};

class FirmwareUpdater {
public:
    virtual ~FirmwareUpdater() = default;

    /** @brief Starts serving the upload page, with a new code. */
    virtual void start() = 0;

    /** @brief Stops serving; uploads are refused from now on. */
    virtual void stop() = 0;

    /** @return How things stand. */
    virtual UpdateStatus status() = 0;
};
