// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file theme.h
 * @brief The "Night sky" colours, shared by every screen. Values are 0xRRGGBB for lv_color_hex().
 */
#pragma once

#include <cstdint>  // uint32_t

namespace theme {

constexpr uint32_t kBackground = 0x0B1630;  ///< Screen background: dark navy.
constexpr uint32_t kTile = 0x17264A;        ///< Rounded tiles and buttons: a lighter navy.
constexpr uint32_t kAccent = 0x7CC4FF;      ///< Captions and icons: light blue.
constexpr uint32_t kText = 0xEAF2FF;        ///< Main text: nearly white.
constexpr uint32_t kMuted = 0x9FB3D1;       ///< Secondary text, such as the tap hint.
constexpr uint32_t kLocation = 0xFF9F1C;    ///< Pin and location name: always orange.
constexpr uint32_t kDoubtful = 0xFF5C5C;    ///< Airport codes the heading disagrees with: red.

// The Christmas greeting.
constexpr uint32_t kTree = 0x1F8A4C;        ///< Branches: green.
constexpr uint32_t kTrunk = 0x8A5A2B;       ///< Trunk: brown.
constexpr uint32_t kLightRed = 0xFF3B3B;    ///< Tree light, and the plane's nose.
constexpr uint32_t kLightGold = 0xFFD23F;   ///< Tree light, star and title.
constexpr uint32_t kLightBlue = 0x5AC8FF;   ///< Tree light.

}  // namespace theme
