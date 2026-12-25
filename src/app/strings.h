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

/** The eight compass points, clockwise from north, in the order geo::compass_index() counts. */
constexpr const char* kCompassPoints[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

/** Heading value when unknown. */
constexpr const char* kHeadingUnknown = "--";

/** Distance in the badge. `%.1f` is km from the viewer. */
constexpr const char* kDistanceFmt = "%.1f";

/** Distance when unknown. */
constexpr const char* kDistanceUnknown = "--";

/** Under the distance: the unit and the direction to look. `%s` is a compass point. */
constexpr const char* kDistanceUnitFmt = "km %s";

/** Under the distance when the direction is unknown. */
constexpr const char* kDistanceUnit = "km";

/** The same two, in miles. */
constexpr const char* kDistanceUnitMilesFmt = "mi %s";
constexpr const char* kDistanceUnitMiles = "mi";

// Touch calibration on the device (the arrows are drawn in the screen's corners).
constexpr const char* kTouchCalibrate = "Tap each corner arrow";

// Adding and editing saved networks and locations.
constexpr const char* kAddNetwork = "+ Add a network";
constexpr const char* kAddLocation = "+ Add a location";
constexpr const char* kNewNetwork = "New network";
constexpr const char* kNewLocation = "New location";
constexpr const char* kEditNetwork = "Network";
constexpr const char* kEditLocation = "Location";
constexpr const char* kScanning = "Scanning...";
constexpr const char* kChooseNetwork = "Choose a network";
constexpr const char* kOtherNetwork = "Type the name...";
constexpr const char* kName = "Name";
constexpr const char* kPassword = "Password";
constexpr const char* kNoPassword = "none";
constexpr const char* kHiddenPassword = "********";
constexpr const char* kUsualLocation = "Usual location";
constexpr const char* kNoLocation = "None";
constexpr const char* kLatitude = "Latitude";
constexpr const char* kLongitude = "Longitude";
constexpr const char* kNotSet = "not set";
constexpr const char* kCoordinateFmt = "%.5f";
constexpr const char* kCoordinateChars = "0123456789.-";
constexpr const char* kSave = "Save";
constexpr const char* kDelete = "Delete";
constexpr const char* kDeleteAgain = "Tap again to delete";
constexpr const char* kErrorNoName = "Give it a name";
constexpr const char* kErrorNameTaken = "That name is already used";
constexpr const char* kErrorShortPassword = "Password needs 8 characters or more";
constexpr const char* kErrorLatitude = "Latitude must be -90 to 90";
constexpr const char* kErrorLongitude = "Longitude must be -180 to 180";
constexpr const char* kErrorFull = "No room: delete one first";
constexpr const char* kErrorLastLocation = "Keep at least one location";

// Settings screens.
constexpr const char* kRestore = "Restore original lists";
constexpr const char* kRestoreAgain = "Tap again to restore";
constexpr const char* kSettings = "Settings";
constexpr const char* kWifi = "Wi-Fi";
constexpr const char* kLocation = "Location";
constexpr const char* kDisplay = "Display";
constexpr const char* kAuto = "Auto";
constexpr const char* kMatchWifi = "Match Wi-Fi";
constexpr const char* kRadius = "Radius";
constexpr const char* kCardTime = "Card time";
constexpr const char* kBrightness = "Brightness";
constexpr const char* kUnits = "Units";
constexpr const char* kKm = "km";
constexpr const char* kMiles = "miles";
constexpr const char* kRadiusKmFmt = "%u km";
constexpr const char* kRadiusMilesFmt = "%u mi";
constexpr const char* kSecondsFmt = "%u s";
constexpr const char* kPercentFmt = "%u%%";
constexpr const char* kMinus = "-";
constexpr const char* kPlus = "+";

// Made-up saved lists for the simulator: public places only.
constexpr const char* kSimNetworkName = "Sim Wi-Fi";
constexpr const char* kSimOtherNetworkName = "Sim Office";
constexpr const char* kSimOtherLocationName = "Midtown Atlanta";

/** Shown instead of a callsign when the aircraft didn't send one. */
constexpr const char* kNoCallsign = "(no callsign)";

/** Airline line for a flight with no airline. `%s` is the registered owner. */
constexpr const char* kPrivateOwnerFmt = "Private: %s";

/** Route tile when the listed route doesn't fit where the aircraft is. */
constexpr const char* kRouteUnknown = "Unknown route";

/** Which card of how many, e.g. "2 / 23". Both `%u` are 1-based counts. */
constexpr const char* kCardPositionFmt = "%u / %u";

/** Shown when there are no aircraft in the air nearby. */
constexpr const char* kNoFlights = "No flights overhead";

// What the empty card says instead, when "no flights" would not be true.
constexpr const char* kConnecting = "Connecting to Wi-Fi...";
constexpr const char* kLooking = "Looking for flights...";
constexpr const char* kNoWifi = "No Wi-Fi";
constexpr const char* kNoData = "Can't get flight data";

// Shown in place of the tap hint while the flights on screen may be out of date.
constexpr const char* kOffline = "Offline";
constexpr const char* kNotUpdating = "Not updating";

// Beside a saved network on the Wi-Fi page.
constexpr const char* kConnected = "Connected";
constexpr const char* kJoinFailed = "Couldn't connect";

/** Hint at the bottom of the card. */
constexpr const char* kTapForNext = "Tap for next";

/** Location name of the built-in demo data's viewer (Atlanta airport). */
constexpr const char* kDemoLocationName = "ATL airport";

// The Christmas greeting shown at start-up. A board can use its own wording (secrets.h), so
// nobody's name needs to be here.
constexpr const char* kGreetingTitle = "Merry Christmas!";
constexpr const char* kGreetingDate = "12/25/2026";
constexpr const char* kGreetingFrom = "Love,\nfrom all of us";

// Santa's card. All made up.
constexpr const char* kSantaCallsign = "NPX1225";
constexpr const char* kSantaAirline = "North Pole Express";
constexpr const char* kNorthPoleCode = "NPL";
constexpr const char* kSantaAircraft = "Kringle SleighLiner 900";
constexpr const char* kSantaHome = "HOME";  ///< Airport-style code, unless a board has its own (secrets.h).

// Update over Wi-Fi: the board's screen.
constexpr const char* kUpdate = "Update";
constexpr const char* kUpdateOpen = "On the same Wi-Fi, open this in a browser:";
constexpr const char* kUpdateAddressFmt = "http://%s";
constexpr const char* kUpdateCode = "Then enter this code:";
constexpr const char* kUpdateNoNetwork = "Not on Wi-Fi yet";
constexpr const char* kUpdateReady = "Waiting for the file";
constexpr const char* kUpdateReceivingFmt = "Receiving: %u KB";
constexpr const char* kUpdateRestarting = "Installed. Restarting...";
constexpr const char* kUpdateFailed = "That didn't work. Try again.";
constexpr const char* kUpdateLocked = "Too many wrong codes. Go back and reopen.";
constexpr const char* kUpdateVersionFmt = "Current version: %s";

// The page the browser shows. The code goes in the address so it is known before the file arrives.
constexpr const char* kUpdatePageHtml =
    "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
    "<title>Flight wall update</title><body style='font-family:sans-serif;margin:2em'>"
    "<h2>Flight wall update</h2>"
    "<form method=post enctype=multipart/form-data "
    "onsubmit=\"this.action='/update?code='+encodeURIComponent(this.code.value);"
    "this.send.disabled=true;this.send.value='Uploading...'\">"
    "<p>Code on the screen: <input name=code inputmode=numeric maxlength=4 size=5 required></p>"
    "<p><input type=file name=firmware accept=.bin required></p>"
    "<p><input type=submit name=send value=Upload></p></form>";
constexpr const char* kUpdateOkHtml = "<p>Installed. The board is restarting.</p>";
constexpr const char* kUpdateRefusedHtml =
    "<p>Not installed. Check the code and the file, then <a href=/>try again</a>.</p>";

// Nightly screen-off.
constexpr const char* kTimeNowFmt = "Time now: %s (Eastern)";
constexpr const char* kTimeUnknown = "Not set yet";  ///< No clock until the network has given one.
constexpr const char* kScreenOffAt = "Screen off at";
constexpr const char* kScreenOnAt = "Screen on at";
constexpr const char* kNever = "Never";
constexpr const char* kTimeFmt = "%d:%02d %s";  ///< 12-hour clock: hour, minute, AM or PM.
constexpr const char* kHour = "Hour";
constexpr const char* kMinute = "Minute";
constexpr const char* kAmPm = "AM / PM";
constexpr const char* kAm = "AM";
constexpr const char* kPm = "PM";

}  // namespace strings
