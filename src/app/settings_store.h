// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file settings_store.h
 * @brief Where saved settings live. One implementation per platform (flash, file, or memory).
 */
#pragma once

#include <cstddef>  // size_t

/** Keeps one small block of bytes across restarts. */
class SettingsStore {
public:
    virtual ~SettingsStore() = default;

    /**
     * @brief Reads the saved block.
     *
     * @param data  Receives @p size bytes when this returns true.
     * @param size  Size expected.
     * @return True only if a block of exactly this size was saved.
     */
    virtual bool load(void* data, size_t size) = 0;

    /**
     * @brief Replaces the saved block.
     *
     * @param data  Bytes to keep.
     * @param size  How many.
     * @return True if they were stored.
     */
    virtual bool save(const void* data, size_t size) = 0;
};
