// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file quiet_hours.cpp @brief See quiet_hours.h. */
#include "app/quiet_hours.h"

namespace quiet {

/** See quiet_hours.h. */
bool contains(uint16_t off, uint16_t on, int minute) {
    if (off >= kNever) {
        return false;
    }
    if (off <= on) {
        return minute >= off && minute < on;  // empty when equal
    }
    return minute >= off || minute < on;  // runs over midnight
}

}  // namespace quiet
