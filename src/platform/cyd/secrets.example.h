// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file secrets.example.h
 * @brief Template for secrets.h, which holds the values that must never be committed.
 *
 * To set up:
 *   1. Copy this file to secrets.h in the same folder (src/platform/cyd/).
 *   2. Replace every placeholder below with your own value.
 *
 * secrets.h is listed in .gitignore, so git never sees it. Keep it that way: this repository
 * is public, and these values are private. That includes your location: share it with nobody
 * who doesn't need it.
 */
#pragma once

namespace secrets {

// ---------------------------------------------------------------------------------------------
// Wi-Fi. The ESP32 only connects to 2.4 GHz networks (not 5 GHz).
// ---------------------------------------------------------------------------------------------

/** Name of your Wi-Fi network, exactly as it appears when you search for networks. */
constexpr const char* kWifiSsid = "your-network-name";

/** Password for that network. */
constexpr const char* kWifiPassword = "your-wifi-password";

// ---------------------------------------------------------------------------------------------
// OpenSky Network OAuth client. Create one in your OpenSky account settings; it gives you a
// client ID and a client secret, which are exchanged for short-lived access tokens.
// ---------------------------------------------------------------------------------------------

/** OpenSky OAuth client ID. */
constexpr const char* kOpenSkyClientId = "your-opensky-client-id";

/** OpenSky OAuth client secret. Treat it like a password. */
constexpr const char* kOpenSkyClientSecret = "your-opensky-client-secret";

// ---------------------------------------------------------------------------------------------
// Where you are: the center of the area searched for aircraft, and the point distances are
// measured from. Decimal degrees: north and east are positive, south and west are negative.
// ---------------------------------------------------------------------------------------------

/** Your latitude, in degrees north. 0.0 is a placeholder; the equator is not where you live. */
constexpr double kObserverLatDeg = 0.0;

/** Your longitude, in degrees east (negative in the Americas). 0.0 is a placeholder. */
constexpr double kObserverLonDeg = 0.0;

}  // namespace secrets
