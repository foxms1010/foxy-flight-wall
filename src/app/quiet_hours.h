// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file quiet_hours.h
 * @brief The nightly screen-off times a viewer can choose.
 */
#pragma once

#include <cstdint>  // uint16_t

namespace quiet {

// Times are minutes after midnight, 0 to 1439.
constexpr uint16_t kNever = 24 * 60;             ///< As the off time: the screen stays on.
constexpr uint16_t kDefaultOffMinute = 22 * 60;  ///< Where setting an off time starts from.
constexpr uint16_t kDefaultOnMinute = 7 * 60;    ///< When the screen comes back on a new board.

/**
 * @param off     When the screen goes off, or kNever.
 * @param on      When it comes back; the same as @p off means never off.
 * @param minute  Local time now.
 * @return Whether the screen should be off then.
 */
bool contains(uint16_t off, uint16_t on, int minute);

}  // namespace quiet
