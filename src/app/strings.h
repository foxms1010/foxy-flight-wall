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

// ---------------------------------------------------------------------------------------------
// Flight card. Formats are printf-style; numbers are already rounded and converted to units.
// Only ASCII is used, because the built-in LVGL font has no degree sign or em dash.
// ---------------------------------------------------------------------------------------------

/** Small captions above the three numbers. */
constexpr const char* kAltitudeCaption = "ALTITUDE";
constexpr const char* kSpeedCaption = "SPEED";
constexpr const char* kHeadingCaption = "HEADING";

/** Altitude value. `%ld` is feet. */
constexpr const char* kAltitudeFmt = "%ld ft";

/** Altitude value when the aircraft didn't report one. */
constexpr const char* kAltitudeUnknown = "--";

/** Speed value. `%ld` is knots. */
constexpr const char* kSpeedFmt = "%ld kt";

/** Speed value when unknown. */
constexpr const char* kSpeedUnknown = "--";

/** Heading value. `%ld` is degrees from north. */
constexpr const char* kHeadingFmt = "%ld deg";

/** Heading value when unknown. */
constexpr const char* kHeadingUnknown = "--";

/** Distance line. `%.1f` is km from the viewer. */
constexpr const char* kDistanceFmt = "%.1f km away";

/** Distance line when unknown. */
constexpr const char* kDistanceUnknown = "-- km away";

/** Shown instead of a callsign when the aircraft didn't send one. */
constexpr const char* kNoCallsign = "(no callsign)";

/** Airline line for a flight with no airline. `%s` is the registered owner. */
constexpr const char* kPrivateOwnerFmt = "Private: %s";

/** Route line. The two `%s` are the departure and arrival airport codes, e.g. "BOS > ATL". */
constexpr const char* kRouteFmt = "%s > %s";

/** Route line when the listed route doesn't fit where the aircraft is. */
constexpr const char* kRouteUnknown = "Unknown route";

/** Which card of how many, e.g. "2 / 23". Both `%u` are 1-based counts. */
constexpr const char* kCardPositionFmt = "%u / %u";

/** Shown when there are no aircraft in the air nearby. */
constexpr const char* kNoFlights = "No flights overhead";

/** Hint at the bottom of the card. */
constexpr const char* kTapForNext = "Tap for next";

}  // namespace strings
