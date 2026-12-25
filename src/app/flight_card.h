// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_card.h
 * @brief The "Night sky" screen that shows one aircraft.
 *
 * Top to bottom: callsign and airline with a distance badge; a route tile; altitude, speed and
 * heading tiles; aircraft type and card counter; then the gear button, the location name and
 * the tap hint. Fonts and spacing come from the display size. Built once with
 * flight_card_create(), then refilled with flight_card_show(). Hardware-independent: only LVGL.
 */
#pragma once

#include <lvgl.h>

#include <cstddef>  // size_t

#include "app/flight.h"
#include "app/santa.h"
#include "app/strings.h"

/** Unit conversions for display. Flights are stored in SI units (see flight.h). */
namespace units {

constexpr double kFeetPerMetre = 3.28084;  ///< Aviation altitudes are in feet.
constexpr double kMilesPerKm = 0.621371;   ///< For distances shown in miles.
constexpr double kKnotsPerMps = 1.943844;  ///< Aviation speeds are in knots.

}  // namespace units

/**
 * @brief Handles to the card's widgets, returned instead of kept in globals.
 */
struct FlightCardHandles {
    lv_obj_t* root;           ///< Full-size container. Tap target: the app listens for clicks on it.
    lv_obj_t* callsign;       ///< Callsign, the card's title; also the "no flights" message.
    lv_obj_t* airline;        ///< Airline name or "Private: <owner>"; blank when unknown.
    lv_obj_t* badge;          ///< Top-right tile holding the two labels below.
    lv_obj_t* distance;       ///< Distance from the viewer, e.g. "12.3".
    lv_obj_t* distance_unit;  ///< "km NW": unit and the direction to look.
    lv_obj_t* route_tile;     ///< Tile holding the route or "Unknown route".
    lv_obj_t* origin;         ///< Departure airport code.
    lv_obj_t* plane;          ///< Plane icon between the two codes.
    lv_obj_t* destination;    ///< Arrival airport code.
    lv_obj_t* reindeer;       ///< Flies in the plane's place on Santa's card.
    lv_obj_t* route_unknown;  ///< "Unknown route", shown instead of the three above.
    lv_obj_t* stats;          ///< Row of the altitude, speed and heading tiles.
    lv_obj_t* altitude;       ///< Altitude in feet.
    lv_obj_t* speed;          ///< Ground speed in knots.
    lv_obj_t* heading_arrow;  ///< Arrow pointing where the aircraft is flying.
    lv_obj_t* heading;        ///< Compass point the aircraft is flying, e.g. "NE".
    lv_obj_t* details;        ///< Row of the aircraft type and card counter.
    lv_obj_t* aircraft;       ///< Aircraft type; blank when unknown.
    lv_obj_t* position;       ///< "n / total" card counter.
    lv_obj_t* gear;           ///< Settings button. Its taps do not reach the root.
    lv_obj_t* moon;           ///< Screen-off button, beside the gear.
    lv_obj_t* pin;            ///< Map pin icon beside the location name.
    lv_obj_t* location;       ///< Name of the place being watched from.
    lv_obj_t* hint;           ///< "Tap for next"; blank when there are no flights.
    bool miles;               ///< Distances in miles; set with flight_card_set_units().
    const char* warning;      ///< Replaces the tap hint if not null; see flight_card_set_warning().
};

/**
 * @brief Builds an empty flight card filling @p parent.
 *
 * @pre lv_init() has been called and a display exists. Its size picks the fonts and spacing.
 * @param parent  Object to build the card in, usually lv_screen_active().
 * @return Handles to the card's widgets. All labels start empty.
 */
FlightCardHandles flight_card_create(lv_obj_t* parent);

/**
 * @brief Sets the location name in the bottom row. It stays until set again.
 *
 * @param card  Card from flight_card_create().
 * @param name  Name to show; cut short with "..." if it doesn't fit. Only characters in
 *              LVGL's built-in fonts (plain ASCII) can be drawn.
 */
void flight_card_set_location(const FlightCardHandles& card, const char* name);

/**
 * @brief Chooses km or miles for the distance. Takes effect at the next flight_card_show().
 *
 * @param card   Card from flight_card_create().
 * @param miles  True for miles.
 */
void flight_card_set_units(FlightCardHandles& card, bool miles);

/**
 * @brief Fills the card with one aircraft.
 *
 * Converts altitude to feet and speed to knots, rounds to whole numbers, and shows "--" for
 * values the aircraft didn't report. The airline line is blank until the flight's route has been
 * looked up. The route tile says "Unknown route" until a route that fits the aircraft's
 * position is known, and shows the airport codes in red if the aircraft is flying away from the
 * destination. A flight with no airline shows "Private: <registered owner>".
 *
 * @param card         Card from flight_card_create().
 * @param flight       Aircraft to show.
 * @param distance_km  Distance from the viewer, in km (NaN if unknown).
 * @param bearing_deg  Direction from the viewer to the aircraft, degrees clockwise from north
 *                     (NaN if unknown).
 * @param index        0-based position of this aircraft in the list.
 * @param count        Number of aircraft in the list.
 */
void flight_card_show(const FlightCardHandles& card, const Flight& flight, double distance_km,
                      double bearing_deg, size_t index, size_t count);

/**
 * @brief Fills the card with Santa's sleigh, laid out like any flight but with a reindeer for
 *        the plane. No distance filter or route checks apply.
 *
 * @param card    Card from flight_card_create().
 * @param status  Where the sleigh is; leg must not be kNone.
 * @param home    Short code for home, shown like an airport code.
 * @param index   0-based position in the rotation.
 * @param count   Number of cards in the rotation.
 */
void flight_card_show_santa(const FlightCardHandles& card, const SantaStatus& status, const char* home,
                            size_t index, size_t count);

/**
 * @brief Shows a message in place of a flight, leaving only the gear and location below it.
 *
 * @param card     Card from flight_card_create().
 * @param message  Why there is no flight.
 */
void flight_card_show_empty(const FlightCardHandles& card, const char* message = strings::kNoFlights);

/**
 * @brief Puts a warning where the tap hint is, on cards showing a flight. It stays until cleared.
 *
 * @param card  Card from flight_card_create().
 * @param text  The warning, or "" to show the tap hint again. Must outlive the card.
 */
void flight_card_set_warning(FlightCardHandles& card, const char* text);
