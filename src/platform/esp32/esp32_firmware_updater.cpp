// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file esp32_firmware_updater.cpp @brief See esp32_firmware_updater.h. */
#if FLIGHTWALL_OTA

#include "platform/esp32/esp32_firmware_updater.h"

#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include <cstdio>  // snprintf

#include "app/strings.h"
#include "platform/esp32/esp32_config.h"

namespace {

WebServer s_server(platform_cfg::kUpdatePort);  ///< Used by the server task only.

}  // namespace

/**
 * The Arduino core calls this at boot; true stops it keeping a new program at once, so that
 * confirm_when_healthy() decides. C linkage: the core declares it in a C file.
 */
extern "C" bool verifyRollbackLater() { return true; }

/** See the header. */
void Esp32FirmwareUpdater::confirm_when_healthy() {
    static bool confirmed = false;
    if (!confirmed && millis() >= platform_cfg::kHealthyAfterMs) {
        confirmed = true;
        esp_ota_mark_app_valid_cancel_rollback();  // no effect unless it was just installed
    }
}

/** See the header. */
void Esp32FirmwareUpdater::start() {
    portENTER_CRITICAL(&lock_);
    gate_.open(esp_random());
    state_ = UpdateState::kReady;
    received_kb_ = 0;
    wanted_ = true;
    portEXIT_CRITICAL(&lock_);
    if (task_ == nullptr) {  // made on first use; it then stays, idle while the page is closed
        xTaskCreate(task_entry, "update", platform_cfg::kUpdateTaskStack, this, 1, &task_);
    }
}

/** See the header. */
void Esp32FirmwareUpdater::stop() {
    portENTER_CRITICAL(&lock_);
    gate_.close();
    wanted_ = false;
    portEXIT_CRITICAL(&lock_);
}

/** See the header. */
UpdateStatus Esp32FirmwareUpdater::status() {
    UpdateStatus out{};
    portENTER_CRITICAL(&lock_);
    out.state = gate_.locked() ? UpdateState::kLocked : state_;
    out.received_kb = received_kb_;
    char code[sizeof(out.code)];
    memcpy(code, gate_.code(), strlen(gate_.code()) + 1);
    portEXIT_CRITICAL(&lock_);
    memcpy(out.code, code, strlen(code) + 1);
    static const String version = ESP.getSketchMD5();  // slow the first time, and never changes
    snprintf(out.version, sizeof(out.version), "%s", version.c_str());
    if (WiFi.status() != WL_CONNECTED) {
        out.state = UpdateState::kNoNetwork;
    } else {
        snprintf(out.address, sizeof(out.address), "%s", WiFi.localIP().toString().c_str());
    }
    return out;
}

/** Records how the upload stands, for the screen. */
void Esp32FirmwareUpdater::set_state(UpdateState state, uint32_t received_kb) {
    portENTER_CRITICAL(&lock_);
    state_ = state;
    received_kb_ = received_kb;
    portEXIT_CRITICAL(&lock_);
}

/** FreeRTOS entry. */
void Esp32FirmwareUpdater::task_entry(void* self) { static_cast<Esp32FirmwareUpdater*>(self)->run(); }

/** See the header. */
void Esp32FirmwareUpdater::run() {
    s_server.on("/", HTTP_GET, [] { s_server.send(200, "text/html", strings::kUpdatePageHtml); });
    s_server.on("/update", HTTP_POST, [this] { finish(); }, [this] { receive(); });
    bool serving = false;
    while (true) {
        portENTER_CRITICAL(&lock_);
        const bool wanted = wanted_;
        portEXIT_CRITICAL(&lock_);
        const bool should = wanted && WiFi.status() == WL_CONNECTED;
        if (should && !serving) {
            s_server.begin();
        } else if (!should && serving) {
            s_server.stop();
        }
        serving = should;
        if (serving) {
            s_server.handleClient();  // a whole upload is handled inside this call
        }
        vTaskDelay(pdMS_TO_TICKS(serving ? platform_cfg::kUpdateServeMs : platform_cfg::kUpdateIdleMs));
    }
}

/** See the header. */
void Esp32FirmwareUpdater::receive() {
    HTTPUpload& upload = s_server.upload();
    switch (upload.status) {
        case UPLOAD_FILE_START: {
            const String code = s_server.arg("code");  // from the address, so already here
            portENTER_CRITICAL(&lock_);
            accepted_ = gate_.allow(code.c_str());
            portEXIT_CRITICAL(&lock_);
            installed_ = false;
            // Writes to the spare slot; the running program is untouched.
            accepted_ = accepted_ && Update.begin(UPDATE_SIZE_UNKNOWN);
            set_state(accepted_ ? UpdateState::kReceiving : UpdateState::kFailed);
            break;
        }
        case UPLOAD_FILE_WRITE:
            if (accepted_) {
                accepted_ = Update.write(upload.buf, upload.currentSize) == upload.currentSize;
                set_state(accepted_ ? UpdateState::kReceiving : UpdateState::kFailed, upload.totalSize / 1024);
            }
            break;
        case UPLOAD_FILE_END:
            // end() checks the image and only then makes it the one to start.
            installed_ = accepted_ && Update.end(true);
            break;
        case UPLOAD_FILE_ABORTED:
            Update.abort();
            accepted_ = false;
            set_state(UpdateState::kFailed);
            break;
    }
}

/** See the header. */
void Esp32FirmwareUpdater::finish() {
    if (!installed_) {
        Update.abort();
        set_state(UpdateState::kFailed);
        s_server.send(400, "text/html", strings::kUpdateRefusedHtml);
        return;
    }
    set_state(UpdateState::kRestarting);
    s_server.send(200, "text/html", strings::kUpdateOkHtml);
    delay(platform_cfg::kRestartDelayMs);  // let the reply and the screen's message get out
    ESP.restart();
}

#endif  // FLIGHTWALL_OTA
