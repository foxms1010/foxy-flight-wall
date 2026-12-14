// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file file_settings_store.h
 * @brief The simulator's SettingsStore: a small file in the working folder.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdio>   // fopen, fread, fwrite

#include "app/settings_store.h"

/** Keeps the settings block in one file. */
class FileSettingsStore : public SettingsStore {
public:
    /** @param path  File to use. Must outlive the store. */
    explicit FileSettingsStore(const char* path) : path_(path) {}

    bool load(void* data, size_t size) override {
        FILE* file = fopen(path_, "rb");
        if (file == nullptr) {
            return false;  // nothing saved yet
        }
        const bool ok = fread(data, 1, size, file) == size && fgetc(file) == EOF;  // exact size only
        fclose(file);
        return ok;
    }

    bool save(const void* data, size_t size) override {
        FILE* file = fopen(path_, "wb");
        if (file == nullptr) {
            return false;
        }
        const bool ok = fwrite(data, 1, size, file) == size;
        fclose(file);
        return ok;
    }

private:
    const char* path_;
};
