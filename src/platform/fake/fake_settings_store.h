// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file fake_settings_store.h
 * @brief A SettingsStore held in memory, for tests.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint8_t
#include <cstring>  // memcpy

#include "app/settings_store.h"

/** Keeps the block in a small array. */
class FakeSettingsStore : public SettingsStore {
public:
    bool load(void* data, size_t size) override {
        if (size != size_) {
            return false;  // nothing saved, or a different layout
        }
        memcpy(data, bytes_, size);
        return true;
    }

    bool save(const void* data, size_t size) override {
        if (size > sizeof(bytes_)) {
            return false;
        }
        memcpy(bytes_, data, size);
        size_ = size;
        return true;
    }

private:
    uint8_t bytes_[2048] = {};
    size_t size_ = 0;
};
