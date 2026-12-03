// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_card.cpp
 * @brief Flight card layout and formatting. See flight_card.h.
 */
#include "app/flight_card.h"

#include <cmath>   // std::isnan, std::lround
#include <cstdio>  // snprintf

#include "app/strings.h"

namespace {

/** Layout of the card. A simple column for now; styling comes later. */
namespace card_layout {
constexpr int32_t kPadPx = 10;     ///< Space between the screen edge and the text.
constexpr int32_t kRowGapPx = 4;   ///< Space between lines.
}  // namespace card_layout

/** Longest line the card ever formats, plus margin. */
constexpr size_t kLineSize = 48;

/**
 * @brief Creates an empty label as the next line of the card.
 *
 * @param root  Card container to add it to.
 * @return The new label.
 */
lv_obj_t* add_line(lv_obj_t* root) {
    lv_obj_t* label = lv_label_create(root);
    lv_label_set_text(label, "");
    return label;
}

/**
 * @brief Shows a rounded number with a printf format, or a fallback text if it's unknown.
 *
 * @param label    Label to set.
 * @param value    Number to show, already in display units. NaN means unknown.
 * @param fmt      printf format with one `%ld`.
 * @param unknown  Text to show when @p value is NaN.
 */
void set_number(lv_obj_t* label, double value, const char* fmt, const char* unknown) {
    if (std::isnan(value)) {
        lv_label_set_text(label, unknown);
        return;
    }
    char text[kLineSize];
    snprintf(text, sizeof(text), fmt, std::lround(value));
    lv_label_set_text(label, text);  // LVGL copies the text, so the local buffer is fine
}

}  // namespace

/**
 * @brief Builds the card's container and its labels, top to bottom. See flight_card.h.
 *
 * The container is a flex column, so lines stack without hand-placed coordinates. It stays
 * clickable (the tap target) but not scrollable, so a tap is never taken as a scroll.
 */
FlightCardHandles flight_card_create(lv_obj_t* parent) {
    FlightCardHandles card{};
    card.root = lv_obj_create(parent);
    lv_obj_set_size(card.root, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(card.root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card.root, card_layout::kPadPx, 0);
    lv_obj_set_style_pad_row(card.root, card_layout::kRowGapPx, 0);
    lv_obj_remove_flag(card.root, LV_OBJ_FLAG_SCROLLABLE);

    // Creation order is display order, top to bottom.
    card.callsign = add_line(card.root);
    card.airline = add_line(card.root);
    card.route = add_line(card.root);
    card.country = add_line(card.root);
    card.altitude = add_line(card.root);
    card.speed = add_line(card.root);
    card.heading = add_line(card.root);
    card.distance = add_line(card.root);
    card.position = add_line(card.root);
    card.hint = add_line(card.root);
    return card;
}

/**
 * @brief Fills every line from one flight. See flight_card.h.
 */
void flight_card_show(const FlightCardHandles& card, const Flight& flight, double distance_km,
                      size_t index, size_t count) {
    lv_label_set_text(card.callsign, flight.callsign[0] != '\0' ? flight.callsign : strings::kNoCallsign);
    lv_label_set_text(card.country, flight.origin_country);

    // Airline and route come from a separate lookup and may not have arrived yet: blank until then.
    lv_label_set_text(card.airline, flight.route.airline);
    if (flight.route.origin_iata[0] != '\0' && flight.route.destination_iata[0] != '\0') {
        char route_text[kLineSize];
        snprintf(route_text, sizeof(route_text), strings::kRouteFmt, flight.route.origin_iata,
                 flight.route.destination_iata);
        lv_label_set_text(card.route, route_text);
    } else {
        lv_label_set_text(card.route, "");  // half a route isn't worth showing
    }

    set_number(card.altitude, flight.baro_altitude_m * units::kFeetPerMetre, strings::kAltitudeFmt,
               strings::kAltitudeUnknown);
    set_number(card.speed, flight.velocity_mps * units::kKnotsPerMps, strings::kSpeedFmt,
               strings::kSpeedUnknown);
    set_number(card.heading, flight.heading_deg, strings::kHeadingFmt, strings::kHeadingUnknown);

    char text[kLineSize];
    if (std::isnan(distance_km)) {
        lv_label_set_text(card.distance, strings::kDistanceUnknown);
    } else {
        snprintf(text, sizeof(text), strings::kDistanceFmt, distance_km);
        lv_label_set_text(card.distance, text);
    }

    // People count from 1, so card index 0 is shown as "1 / n".
    snprintf(text, sizeof(text), strings::kCardPositionFmt, static_cast<unsigned>(index + 1),
             static_cast<unsigned>(count));
    lv_label_set_text(card.position, text);
    lv_label_set_text(card.hint, strings::kTapForNext);
}

/**
 * @brief Shows the "no flights" state. See flight_card.h.
 */
void flight_card_show_empty(const FlightCardHandles& card) {
    lv_label_set_text(card.callsign, strings::kNoFlights);
    lv_obj_t* others[] = {card.airline, card.route, card.country, card.altitude, card.speed, card.heading,
                          card.distance, card.position, card.hint};
    for (lv_obj_t* label : others) {
        lv_label_set_text(label, "");
    }
}
