// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file lookup_result.h
 * @brief The outcome of asking a web service about one thing.
 */
#pragma once

/** The outcome of one lookup. */
enum class LookupResult {
    kFound,    ///< The service knows it; the output was filled in.
    kUnknown,  ///< The service doesn't know it (or it isn't a valid key). Worth remembering.
    kFailed,   ///< No usable answer (no network, server error, garbled reply). Worth retrying later.
};
