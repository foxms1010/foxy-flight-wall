// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file esp32_firmware_updater.h
 * @brief FirmwareUpdater for the boards with room for two copies of the program: a small web
 *        server, in its own task so the screen keeps running during an upload.
 */
#pragma once

#include <Arduino.h>  // FreeRTOS

#include "app/firmware_updater.h"
#include "app/update_gate.h"

class Esp32FirmwareUpdater : public FirmwareUpdater {
public:
    /** @copydoc FirmwareUpdater::start */
    void start() override;

    /** @copydoc FirmwareUpdater::stop */
    void stop() override;

    /** @copydoc FirmwareUpdater::status */
    UpdateStatus status() override;

    /**
     * @brief Call from loop(). Once a newly installed program has run for a while, keeps it;
     *        if it crashes before then, the bootloader goes back to the previous one.
     */
    static void confirm_when_healthy();

private:
    static void task_entry(void* self);
    void run();                     ///< The server task.
    void receive();                 ///< One piece of an upload.
    void finish();                  ///< Answers the upload, and restarts if it took.
    void set_state(UpdateState state, uint32_t received_kb = 0);

    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;  ///< Guards the four below.
    UpdateGate gate_;
    UpdateState state_ = UpdateState::kReady;
    uint32_t received_kb_ = 0;
    bool wanted_ = false;  ///< The Update page is open.

    TaskHandle_t task_ = nullptr;
    bool accepted_ = false;  ///< The current upload gave the right code. Server task only.
    bool installed_ = false;  ///< It was written and checked. Server task only.
};
