// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_card.h
 * @brief The screen that shows one aircraft: callsign, altitude, speed, heading, distance.
 *
 * Built once with flight_card_create(), then refilled with flight_card_show() each time the
 * carousel moves. Hardware-independent: only LVGL.
 */
#pragma once

#include <lvgl.h>

#include <cstddef>  // size_t

#include "app/flight.h"

/** Unit conversions for display. Flights are stored in SI units (see flight.h). */
namespace units {

constexpr double kFeetPerMetre = 3.28084;  ///< Aviation altitudes are in feet.
constexpr double kKnotsPerMps = 1.943844;  ///< Aviation speeds are in knots.

}  // namespace units

/**
 * @brief Handles to the card's widgets, returned instead of kept in globals.
 */
struct FlightCardHandles {
    lv_obj_t* root;      ///< Full-size container. Tap target: the app listens for clicks on it.
    lv_obj_t* callsign;  ///< Callsign, the card's title.
    lv_obj_t* airline;   ///< Airline name; blank when unknown.
    lv_obj_t* route;     ///< "BOS > ATL", or "Unknown route".
    lv_obj_t* aircraft;  ///< Aircraft type; blank when unknown.
    lv_obj_t* stats;     ///< Row holding altitude, speed and heading with their captions.
    lv_obj_t* altitude;  ///< Altitude in feet.
    lv_obj_t* speed;     ///< Ground speed in knots.
    lv_obj_t* heading;   ///< Heading in degrees.
    lv_obj_t* distance;  ///< Distance from the viewer in km.
    lv_obj_t* position;  ///< "n / total" card counter.
    lv_obj_t* hint;      ///< "Tap for next" hint.
};

/**
 * @brief Builds an empty flight card filling @p parent.
 *
 * @pre lv_init() has been called and a display exists.
 * @param parent  Object to build the card in, usually lv_screen_active().
 * @return Handles to the card's widgets. All labels start empty.
 */
FlightCardHandles flight_card_create(lv_obj_t* parent);

/**
 * @brief Fills the card with one aircraft.
 *
 * Converts altitude to feet and speed to knots, rounds to whole numbers, and shows "--" for
 * values the aircraft didn't report. The airline line is blank until the flight's route has been
 * looked up. The route line says "Unknown route" until a route that fits the aircraft's
 * position is known. A flight with no airline shows "Private: <registered owner>".
 *
 * @param card         Card from flight_card_create().
 * @param flight       Aircraft to show.
 * @param distance_km  Distance from the viewer, in km (NaN if unknown).
 * @param index        0-based position of this aircraft in the list.
 * @param count        Number of aircraft in the list.
 */
void flight_card_show(const FlightCardHandles& card, const Flight& flight, double distance_km,
                      size_t index, size_t count);

/**
 * @brief Shows the "no flights" message and clears every other line.
 *
 * @param card  Card from flight_card_create().
 */
void flight_card_show_empty(const FlightCardHandles& card);
