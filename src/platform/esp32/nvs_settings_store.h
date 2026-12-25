// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file nvs_settings_store.h
 * @brief The ESP32 boards' SettingsStore: the ESP32's flash key-value storage (NVS).
 */
#pragma once

#include <Preferences.h>

#include <cstddef>  // size_t

#include "app/settings_store.h"
#include "platform/esp32/esp32_config.h"

/** Keeps the settings block under one NVS key. */
class NvsSettingsStore : public SettingsStore {
public:
    /** @param key  Name the block is saved under. Must outlive the store. */
    explicit NvsSettingsStore(const char* key) : key_(key) {}

    bool load(void* data, size_t size) override {
        Preferences nvs;
        if (!nvs.begin(platform_cfg::kNvsNamespace, /*readOnly=*/true)) {
            return false;  // nothing has ever been saved
        }
        const bool ok = nvs.getBytesLength(key_) == size &&
                        nvs.getBytes(key_, data, size) == size;
        nvs.end();
        return ok;
    }

    bool save(const void* data, size_t size) override {
        Preferences nvs;
        if (!nvs.begin(platform_cfg::kNvsNamespace, /*readOnly=*/false)) {
            return false;
        }
        const bool ok = nvs.putBytes(key_, data, size) == size;
        nvs.end();
        return ok;
    }

private:
    const char* key_;
};
