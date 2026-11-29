// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file strings.h
 * @brief All user-visible text in the app, in one place.
 *
 * App code and tests refer to these constants instead of repeating string literals, so the
 * wording can change in one spot (and could later be swapped out per language).
 */
#pragma once

namespace strings {

/** Title shown on the home screen. */
constexpr const char* kHello = "Hello, Foxy Flight Wall!";

/** Text on the demo button before it has been tapped. */
constexpr const char* kTapMe = "Tap me!";

/** printf-style format for the button text after a tap. `%d` is the number of taps. */
constexpr const char* kTappedWithCount = "Tapped %d times!";

}  // namespace strings
