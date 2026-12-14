// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_card.cpp
 * @brief Flight card layout and formatting. See flight_card.h.
 */
#include "app/flight_card.h"

#include "app/flight_list.h"  // flight_position
#include "app/route_check.h"

#include <cmath>   // std::isnan, std::lround
#include <cstdio>  // snprintf

#include "app/strings.h"

namespace {

/**
 * Layout of the card, top to bottom: callsign and counter, airline, route, the three numbers
 * side by side, distance, then aircraft type and tap hint.
 */
namespace card_layout {
constexpr int32_t kPadPx = 10;          ///< Space between the screen edge and the text.
constexpr int32_t kRowGapPx = 6;        ///< Space between rows.
constexpr int32_t kStatWidthPct = 33;   ///< Width of each of the three number columns.
constexpr int32_t kTypeWidthPct = 65;  ///< Leaves room for the tap hint beside it.

const lv_font_t* const kLargeFont = &lv_font_montserrat_28;   ///< Callsign and route.
const lv_font_t* const kMediumFont = &lv_font_montserrat_20;  ///< Airline, numbers, distance.
const lv_font_t* const kSmallFont = &lv_font_montserrat_14;   ///< Captions and footer.
}  // namespace card_layout

/** Longest line the card ever formats, plus margin. */
constexpr size_t kLineSize = 48;

/**
 * @brief Creates an empty label.
 *
 * @param parent  Object to add it to.
 * @param font    Font for its text.
 * @return The new label.
 */
lv_obj_t* add_label(lv_obj_t* parent, const lv_font_t* font) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_label_set_text(label, "");
    return label;
}

/**
 * @brief Keeps a label to one line, ending in "..." if the text is too long for it.
 *
 * @param label  Label to limit.
 * @param width  Width it may use (pixels or lv_pct()).
 */
void limit_to_one_line(lv_obj_t* label, int32_t width) {
    const lv_font_t* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    lv_obj_set_size(label, width, lv_font_get_line_height(font));  // DOT mode needs a fixed height
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
}

/**
 * @brief Creates an invisible box that only arranges its children.
 *
 * It is not clickable, so a tap on it falls through to the card's root.
 *
 * @param parent  Object to add it to.
 * @param width   Width of the box (pixels or lv_pct()).
 * @param flow    Whether children go in a row or a column.
 * @return The new box, as tall as its content.
 */
lv_obj_t* add_box(lv_obj_t* parent, int32_t width, lv_flex_flow_t flow) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);  // no background, border or padding from the theme
    lv_obj_set_size(box, width, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, flow);
    lv_obj_remove_flag(box, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    return box;
}

/**
 * @brief Creates a full-width row with one item at each end.
 *
 * @param parent  Object to add it to.
 * @return The new row.
 */
lv_obj_t* add_split_row(lv_obj_t* parent) {
    lv_obj_t* row = add_box(parent, lv_pct(100), LV_FLEX_FLOW_ROW);
    // Push the two children to the edges and line up their bottoms.
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    return row;
}

/**
 * @brief Creates one number column: a fixed caption with the value under it.
 *
 * @param row      Row to add the column to.
 * @param caption  Caption text.
 * @return The value label.
 */
lv_obj_t* add_stat(lv_obj_t* row, const char* caption) {
    lv_obj_t* column = add_box(row, lv_pct(card_layout::kStatWidthPct), LV_FLEX_FLOW_COLUMN);
    lv_label_set_text(add_label(column, card_layout::kSmallFont), caption);
    return add_label(column, card_layout::kMediumFont);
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

/**
 * @brief Sets the airline line, giving it a second line if the text doesn't fit on one.
 *
 * Text too long even for two lines ends in "...".
 *
 * @param label  The airline label, already limited by limit_to_one_line().
 * @param text   Airline name, "Private: <owner>", or "".
 */
void set_airline(lv_obj_t* label, const char* text) {
    const lv_font_t* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    lv_point_t size;  // how big the text would be if it never wrapped
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t lines = size.x > lv_obj_get_width(label) ? 2 : 1;
    lv_obj_set_height(label, lines * lv_font_get_line_height(font));
    lv_obj_update_layout(label);  // the new height must apply before the text is measured against it
    lv_label_set_text(label, text);
}

}  // namespace

/**
 * @brief Builds the card's container and its labels, top to bottom. See flight_card.h.
 *
 * The container is a flex column, so rows stack without hand-placed coordinates. It stays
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
    lv_obj_t* header = add_split_row(card.root);
    card.callsign = add_label(header, card_layout::kLargeFont);
    card.position = add_label(header, card_layout::kSmallFont);

    card.airline = add_label(card.root, card_layout::kMediumFont);
    limit_to_one_line(card.airline, lv_pct(100));
    card.route = add_label(card.root, card_layout::kLargeFont);

    card.stats = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    card.altitude = add_stat(card.stats, strings::kAltitudeCaption);
    card.speed = add_stat(card.stats, strings::kSpeedCaption);
    card.heading = add_stat(card.stats, strings::kHeadingCaption);

    card.distance = add_label(card.root, card_layout::kMediumFont);

    lv_obj_t* footer = add_split_row(card.root);
    card.aircraft = add_label(footer, card_layout::kSmallFont);
    limit_to_one_line(card.aircraft, lv_pct(card_layout::kTypeWidthPct));
    card.hint = add_label(footer, card_layout::kSmallFont);

    // Work out the sizes now. Until then the one-line labels are zero wide, and text set before
    // the first screen refresh would be cut down to "...".
    lv_obj_update_layout(card.root);
    return card;
}

/**
 * @brief Fills every line from one flight. See flight_card.h.
 */
void flight_card_show(const FlightCardHandles& card, const Flight& flight, double distance_km,
                      size_t index, size_t count) {
    lv_label_set_text(card.callsign, flight.callsign[0] != '\0' ? flight.callsign : strings::kNoCallsign);
    lv_label_set_text(card.aircraft, flight.aircraft.type);

    // Airline and route come from a separate lookup and may not have arrived yet: blank until then.
    // With no airline, say who the aircraft is registered to, but only once we know there is no
    // airline: the route lookup has answered, or there is no callsign to look up.
    const bool no_airline_for_sure = flight.route.checked || flight.callsign[0] == '\0';
    if (flight.route.airline[0] == '\0' && no_airline_for_sure && flight.aircraft.owner[0] != '\0') {
        char owner_text[kLineSize];
        snprintf(owner_text, sizeof(owner_text), strings::kPrivateOwnerFmt, flight.aircraft.owner);
        set_airline(card.airline, owner_text);
    } else {
        set_airline(card.airline, flight.route.airline);
    }
    // Show the route only when both ends are listed and the aircraft could be flying it: a
    // stored route is often for another day's flight. Otherwise say it is unknown.
    const bool complete = flight.route.origin_iata[0] != '\0' && flight.route.destination_iata[0] != '\0';
    if (complete && route_fits(flight.route, flight_position(flight))) {
        char route_text[kLineSize];
        snprintf(route_text, sizeof(route_text), strings::kRouteFmt, flight.route.origin_iata,
                 flight.route.destination_iata);
        lv_label_set_text(card.route, route_text);
    } else {
        lv_label_set_text(card.route, strings::kRouteUnknown);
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
    lv_obj_remove_flag(card.stats, LV_OBJ_FLAG_HIDDEN);  // the empty state may have hidden it
}

/**
 * @brief Shows the "no flights" state. See flight_card.h.
 */
void flight_card_show_empty(const FlightCardHandles& card) {
    lv_label_set_text(card.callsign, strings::kNoFlights);
    lv_obj_t* others[] = {card.airline, card.route, card.aircraft, card.altitude, card.speed, card.heading,
                          card.distance, card.position, card.hint};
    for (lv_obj_t* label : others) {
        lv_label_set_text(label, "");
    }
    lv_obj_add_flag(card.stats, LV_OBJ_FLAG_HIDDEN);  // its captions would otherwise stay
}
