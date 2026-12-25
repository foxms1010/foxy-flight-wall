// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file secrets.example.h
 * @brief Template for secrets.h, which holds the values that must never be committed.
 *
 * To set up:
 *   1. Copy this file to secrets.h in the same folder (src/platform/esp32/).
 *   2. Replace every placeholder below with your own value.
 *
 * secrets.h is listed in .gitignore, so git never sees it. Keep it that way: this repository
 * is public, and these values are private. That includes your location: share it with nobody
 * who doesn't need it.
 */
#pragma once

namespace secrets {

/** A place to watch for aircraft from. */
struct Location {
    const char* name;  ///< Shown on screen (plain ASCII, up to 32 characters).
    double lat;        ///< Degrees north; south is negative.
    double lon;        ///< Degrees east; west (the Americas) is negative.
};

/** A Wi-Fi network the board may join. The ESP32 only sees 2.4 GHz networks, not 5 GHz. */
struct Network {
    const char* ssid;      ///< Exactly as it appears when you search for networks.
    const char* password;  ///< 8 characters or more, or "" for an open network.
    const char* location;  ///< Name of the location used on it by "Match Wi-Fi", or "".
};

// ---------------------------------------------------------------------------------------------
// Locations (up to 5; "ATL airport" is always added as well). One line each. The first is where
// the board starts. 0.0 is a placeholder; the equator is not where you live.
// ---------------------------------------------------------------------------------------------
constexpr Location kLocations[] = {
    {"Home", 0.0, 0.0},
    // {"Office", 0.0, 0.0},
};

// ---------------------------------------------------------------------------------------------
// Wi-Fi networks (up to 5). One line each.
// ---------------------------------------------------------------------------------------------
constexpr Network kNetworks[] = {
    {"your-network-name", "your-wifi-password", "Home"},
    // {"second-network-name", "second-network-password", "Office"},
};

// ---------------------------------------------------------------------------------------------
// OpenSky Network OAuth client. Create one in your OpenSky account settings; it gives you a
// client ID and a client secret, which are exchanged for short-lived access tokens.
// ---------------------------------------------------------------------------------------------

/** OpenSky OAuth client ID. */
constexpr const char* kOpenSkyClientId = "your-opensky-client-id";

/** OpenSky OAuth client secret. Treat it like a password. */
constexpr const char* kOpenSkyClientSecret = "your-opensky-client-secret";

// ---------------------------------------------------------------------------------------------
// The greeting shown at start-up, here so that names stay private. Plain ASCII; "\n" starts a
// new line.
// ---------------------------------------------------------------------------------------------

/** Across the top of the greeting. */
constexpr const char* kGreetingTitle = "Merry Christmas!";

/** Along the bottom of the greeting. */
constexpr const char* kGreetingFrom = "Love,\nfrom all of us";

/** The destination code on Santa's card: three or four letters. */
constexpr const char* kSantaHomeLabel = "HOME";

}  // namespace secrets
