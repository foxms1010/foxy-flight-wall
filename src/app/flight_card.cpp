// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file flight_card.cpp
 * @brief Flight card layout and formatting. See flight_card.h.
 */
#include "app/flight_card.h"

#include <cmath>   // std::isnan, std::lround
#include <cstdio>  // snprintf
#include <initializer_list>

#include "app/flight_list.h"  // flight_position
#include "app/geo.h"          // compass_index
#include "app/icons.h"
#include "app/route_check.h"
#include "app/strings.h"
#include "app/theme.h"

namespace {

/** Sizes that differ between a small and a large screen. */
struct Metrics {
    const lv_font_t* title_font;  ///< Callsign and airport codes.
    const lv_font_t* body_font;   ///< Airline, tile values, distance.
    const lv_font_t* small_font;  ///< Captions and footer lines.
    int32_t pad;                  ///< Space between the screen edge and the content.
    int32_t gap;                  ///< Smallest space between rows and between tiles.
    int32_t tile_pad;             ///< Space inside a tile.
    int32_t radius;               ///< Corner rounding of tiles.
    int32_t badge_width;          ///< Width of the distance badge.
    int32_t bottom_height;        ///< Height of the gear button and its row.
    int32_t line_width;           ///< Thickness of the icons' lines.
};

/** For the 320x240 CYD. */
constexpr Metrics kSmallScreen{&lv_font_montserrat_28, &lv_font_montserrat_20, &lv_font_montserrat_14,
                               6, 4, 4, 8, 84, 30, 2};

/** For an 800x480 panel. */
constexpr Metrics kLargeScreen{&lv_font_montserrat_48, &lv_font_montserrat_32, &lv_font_montserrat_24,
                               14, 8, 10, 14, 170, 56, 3};

/** Screens at least this wide get the large sizes. */
constexpr int32_t kLargeScreenMinWidth = 600;

/** Longest line the card ever formats, plus margin. */
constexpr size_t kLineSize = 48;

constexpr double kMpsPerMph = 0.44704;  ///< Santa's speed is made up in mph.

/**
 * @brief Picks the sizes for the current display.
 *
 * @return Sizes for a large or a small screen.
 */
const Metrics& metrics() {
    return lv_display_get_horizontal_resolution(nullptr) >= kLargeScreenMinWidth ? kLargeScreen : kSmallScreen;
}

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
 * @brief Gives a label its own text colour.
 *
 * @param label  Label to colour.
 * @param color  0xRRGGBB.
 */
void set_color(lv_obj_t* label, uint32_t color) {
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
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
 * @param width   Width of the box (pixels, lv_pct() or LV_SIZE_CONTENT).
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
 * @brief Gives an object the look of a tile: a rounded, lighter navy background.
 *
 * @param obj  Object to style.
 */
void make_tile(lv_obj_t* obj) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(theme::kTile), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, metrics().radius, 0);
    lv_obj_set_style_pad_all(obj, metrics().tile_pad, 0);
}

/**
 * @brief Creates one of the three number tiles: a fixed caption with a value row under it.
 *
 * @param row      Row to add the tile to.
 * @param caption  Caption text.
 * @return The (empty) value row.
 */
lv_obj_t* add_stat_tile(lv_obj_t* row, const char* caption) {
    lv_obj_t* tile = add_box(row, 0, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_grow(tile, 1);  // the three tiles share the width equally
    make_tile(tile);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* title = add_label(tile, metrics().small_font);
    set_color(title, theme::kAccent);
    lv_label_set_text(title, caption);

    lv_obj_t* value = add_box(tile, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(value, metrics().gap, 0);
    lv_obj_set_flex_align(value, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return value;
}

/** Builds the header: callsign and airline on the left, distance badge on the right. */
void build_header(FlightCardHandles& card) {
    const Metrics& m = metrics();
    lv_obj_t* header = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(header, m.gap, 0);

    lv_obj_t* names = add_box(header, 0, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_grow(names, 1);  // whatever the badge doesn't use
    card.callsign = add_label(names, m.title_font);
    limit_to_one_line(card.callsign, lv_pct(100));
    card.airline = add_label(names, m.body_font);
    limit_to_one_line(card.airline, lv_pct(100));
    set_color(card.airline, theme::kMuted);

    card.badge = add_box(header, m.badge_width, LV_FLEX_FLOW_COLUMN);
    make_tile(card.badge);
    lv_obj_set_flex_align(card.badge, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    card.distance = add_label(card.badge, m.body_font);
    card.distance_unit = add_label(card.badge, m.small_font);
    set_color(card.distance_unit, theme::kAccent);
}

/**
 * @brief Shows or hides an object. A hidden one takes no space in its row or column.
 *
 * @param obj      Object to change.
 * @param visible  True to show it.
 */
void set_visible(lv_obj_t* obj, bool visible) {
    if (visible) {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

/** Builds the route tile: origin, plane, destination; or the "Unknown route" line. */
void build_route(FlightCardHandles& card) {
    const Metrics& m = metrics();
    card.route_tile = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    make_tile(card.route_tile);
    lv_obj_set_flex_align(card.route_tile, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    card.origin = add_label(card.route_tile, m.title_font);
    const int32_t plane_size = lv_font_get_line_height(m.title_font);
    card.plane = icons::icon_create(card.route_tile, plane_size, m.line_width, theme::kAccent);
    lv_point_precise_t outline[icons::kPlanePoints];
    icons::plane_outline(plane_size, outline);
    icons::icon_set_points(card.plane, outline, icons::kPlanePoints);
    card.reindeer = icons::reindeer_create(card.route_tile, plane_size, m.line_width, theme::kAccent,
                                           theme::kLightRed);
    lv_obj_add_flag(card.reindeer, LV_OBJ_FLAG_HIDDEN);
    card.destination = add_label(card.route_tile, m.title_font);

    card.route_unknown = add_label(card.route_tile, m.body_font);
    lv_label_set_text(card.route_unknown, strings::kRouteUnknown);
    set_color(card.route_unknown, theme::kMuted);
    // Same height as the airport codes, so the card doesn't shift between flights.
    lv_obj_set_style_pad_ver(
        card.route_unknown,
        (lv_font_get_line_height(m.title_font) - lv_font_get_line_height(m.body_font)) / 2, 0);
}

/** Builds the altitude, speed and heading tiles. */
void build_stats(FlightCardHandles& card) {
    const Metrics& m = metrics();
    card.stats = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(card.stats, m.gap, 0);
    card.altitude = add_label(add_stat_tile(card.stats, strings::kAltitudeCaption), m.body_font);
    card.speed = add_label(add_stat_tile(card.stats, strings::kSpeedCaption), m.body_font);

    lv_obj_t* heading_row = add_stat_tile(card.stats, strings::kHeadingCaption);
    card.heading_arrow = icons::icon_create(heading_row, lv_font_get_line_height(m.body_font), m.line_width,
                                            theme::kAccent);
    card.heading = add_label(heading_row, m.body_font);
}

/** Builds the row with the aircraft type and the card counter. */
void build_details(FlightCardHandles& card) {
    const Metrics& m = metrics();
    card.details = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(card.details, m.gap, 0);
    card.aircraft = add_label(card.details, m.small_font);
    limit_to_one_line(card.aircraft, 0);
    lv_obj_set_flex_grow(card.aircraft, 1);  // whatever the counter doesn't use
    card.position = add_label(card.details, m.small_font);
    set_color(card.position, theme::kMuted);
}

/** @return Width of the gear and moon buttons. */
int32_t button_width(const Metrics& m) { return m.bottom_height * 5 / 4; }

/** Builds the bottom row: gear lower left, pin and location in the middle, hint lower right. */
void build_bottom(FlightCardHandles& card) {
    const Metrics& m = metrics();
    lv_obj_t* row = add_box(card.root, lv_pct(100), LV_FLEX_FLOW_ROW);
    lv_obj_set_layout(row, LV_LAYOUT_NONE);  // each item is placed against an edge or the centre
    lv_obj_set_height(row, m.bottom_height);

    card.gear = lv_obj_create(row);
    lv_obj_remove_style_all(card.gear);
    make_tile(card.gear);
    lv_obj_set_style_pad_all(card.gear, 0, 0);
    lv_obj_set_size(card.gear, button_width(m), m.bottom_height);
    lv_obj_remove_flag(card.gear, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_ext_click_area(card.gear, m.pad * 2);  // easier to hit with a finger or stylus
    lv_obj_align(card.gear, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t* symbol = add_label(card.gear, m.body_font);
    lv_label_set_text(symbol, LV_SYMBOL_SETTINGS);
    set_color(symbol, theme::kAccent);
    lv_obj_center(symbol);

    // The moon: a disc with a second, tile-coloured disc bitten out of it.
    card.moon = lv_obj_create(row);
    lv_obj_remove_style_all(card.moon);
    make_tile(card.moon);
    lv_obj_set_style_pad_all(card.moon, 0, 0);
    lv_obj_set_size(card.moon, button_width(m), m.bottom_height);
    lv_obj_remove_flag(card.moon, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(card.moon, LV_OBJ_FLAG_USER_1);  // lets tests find it
    lv_obj_align(card.moon, LV_ALIGN_LEFT_MID, button_width(m) + m.gap, 0);
    const int32_t disc = m.bottom_height * 3 / 5;
    for (int bite = 0; bite < 2; ++bite) {
        lv_obj_t* circle = lv_obj_create(card.moon);
        lv_obj_remove_style_all(circle);
        lv_obj_set_size(circle, disc, disc);
        lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(circle, lv_color_hex(bite ? theme::kTile : theme::kAccent), 0);
        lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
        lv_obj_remove_flag(circle, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_align(circle, LV_ALIGN_CENTER, bite * disc / 3, -bite * disc / 4);
    }

    lv_obj_t* place = add_box(row, LV_SIZE_CONTENT, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(place, m.gap, 0);
    lv_obj_set_flex_align(place, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(place, LV_ALIGN_CENTER, 0, 0);
    const int32_t pin_size = lv_font_get_line_height(m.small_font);
    card.pin = icons::pin_create(place, pin_size, theme::kLocation, theme::kBackground);
    card.location = add_label(place, m.small_font);
    set_color(card.location, theme::kLocation);

    card.hint = add_label(row, m.small_font);
    set_color(card.hint, theme::kMuted);
    lv_obj_align(card.hint, LV_ALIGN_RIGHT_MID, 0, 0);
}

/**
 * @brief Shows or hides everything that only makes sense with a flight on the card.
 *
 * @param card     Card to change.
 * @param visible  True when there is a flight.
 */
void set_flight_rows_visible(const FlightCardHandles& card, bool visible) {
    for (lv_obj_t* obj : {card.badge, card.route_tile, card.stats, card.details, card.airline}) {
        set_visible(obj, visible);
    }
    // With nothing in the middle, push the bottom row down instead of spreading two rows apart.
    lv_obj_set_flex_align(card.root, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    // Apply the new widths now: a one-line label cuts its text to fit the width it has.
    lv_obj_update_layout(card.root);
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
 * @brief Sets the airline line. Text too long for one line gets two, in the small font.
 *
 * Text too long even for that ends in "...".
 *
 * @param label  The airline label, already limited by limit_to_one_line().
 * @param text   Airline name, "Private: <owner>", or "".
 */
void set_airline(lv_obj_t* label, const char* text) {
    const Metrics& m = metrics();
    lv_point_t size;  // how big the text would be if it never wrapped
    lv_text_get_size(&size, text, m.body_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const bool wraps = size.x > lv_obj_get_width(label);
    const lv_font_t* font = wraps ? m.small_font : m.body_font;
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_height(label, (wraps ? 2 : 1) * lv_font_get_line_height(font));
    lv_obj_update_layout(label);  // the new height must apply before the text is measured against it
    lv_label_set_text(label, text);
}

/**
 * @brief Fills the airline line: the airline, else the private owner once that is certain.
 *
 * @param label   The airline label.
 * @param flight  Aircraft being shown.
 */
void show_airline(lv_obj_t* label, const Flight& flight) {
    // "Private" may only be said once we know there is no airline: the route lookup has
    // answered, or there is no callsign to look up.
    const bool no_airline_for_sure = flight.route.checked || flight.callsign[0] == '\0';
    if (flight.route.airline[0] == '\0' && no_airline_for_sure && flight.aircraft.owner[0] != '\0') {
        char owner_text[kLineSize];
        snprintf(owner_text, sizeof(owner_text), strings::kPrivateOwnerFmt, flight.aircraft.owner);
        set_airline(label, owner_text);
    } else {
        set_airline(label, flight.route.airline);  // "" until the lookup has answered
    }
}

/**
 * @brief Fills the route tile.
 *
 * The route is shown only when both ends are listed and the aircraft could be flying it: a
 * stored route is often for another day's flight. A route that fits the position but not the
 * heading is shown with the airport codes in red.
 *
 * @param card    Card to fill.
 * @param flight  Aircraft being shown.
 */
void show_route(const FlightCardHandles& card, const Flight& flight) {
    const bool complete = flight.route.origin_iata[0] != '\0' && flight.route.destination_iata[0] != '\0';
    const bool shown = complete && route_fits(flight.route, flight_position(flight));
    if (shown) {
        lv_label_set_text(card.origin, flight.route.origin_iata);
        lv_label_set_text(card.destination, flight.route.destination_iata);
        const uint32_t color = heading_fits(flight.route, flight_position(flight), flight.heading_deg,
                                           flight.baro_altitude_m)
                                   ? theme::kText
                                   : theme::kDoubtful;
        set_color(card.origin, color);
        set_color(card.destination, color);
    }
    set_visible(card.origin, shown);
    set_visible(card.plane, shown);
    set_visible(card.destination, shown);
    set_visible(card.route_unknown, !shown);
}

/**
 * @brief Fills the badge with the distance and the direction to look.
 *
 * @param card         Card to fill.
 * @param distance_km  Distance from the viewer, or NaN.
 * @param bearing_deg  Direction from the viewer to the aircraft, or NaN.
 */
void show_badge(const FlightCardHandles& card, double distance_km, double bearing_deg) {
    char text[kLineSize];
    if (std::isnan(distance_km)) {
        lv_label_set_text(card.distance, strings::kDistanceUnknown);
    } else {
        const double value = card.miles ? distance_km * units::kMilesPerKm : distance_km;
        snprintf(text, sizeof(text), strings::kDistanceFmt, value);
        lv_label_set_text(card.distance, text);
    }
    if (std::isnan(bearing_deg)) {
        lv_label_set_text(card.distance_unit, card.miles ? strings::kDistanceUnitMiles : strings::kDistanceUnit);
    } else {
        snprintf(text, sizeof(text), card.miles ? strings::kDistanceUnitMilesFmt : strings::kDistanceUnitFmt,
                 strings::kCompassPoints[geo::compass_index(bearing_deg)]);
        lv_label_set_text(card.distance_unit, text);
    }
}

/**
 * @brief Fills the heading tile with an arrow and the compass point the aircraft is flying.
 *
 * @param card         Card to fill.
 * @param heading_deg  Track over the ground, or NaN.
 */
void show_heading(const FlightCardHandles& card, double heading_deg) {
    const bool known = !std::isnan(heading_deg);
    if (known) {
        lv_point_precise_t outline[icons::kArrowPoints];
        icons::arrow_outline(heading_deg, lv_obj_get_style_width(card.heading_arrow, LV_PART_MAIN), outline);
        icons::icon_set_points(card.heading_arrow, outline, icons::kArrowPoints);
    }
    set_visible(card.heading_arrow, known);
    lv_label_set_text(card.heading, known ? strings::kCompassPoints[geo::compass_index(heading_deg)]
                                          : strings::kHeadingUnknown);
}

/** Fills the bottom-right text of a card with a flight: the warning if any, else the tap hint. */
void show_hint(const FlightCardHandles& card) {
    set_color(card.hint, card.warning != nullptr ? theme::kDoubtful : theme::kMuted);
    lv_label_set_text(card.hint, card.warning != nullptr ? card.warning : strings::kTapForNext);
}

}  // namespace

/**
 * @brief Builds the card's rows, top to bottom. See flight_card.h.
 *
 * The root is a flex column that spreads the rows over the screen's height. It stays clickable
 * (the tap target) but not scrollable, so a tap is never taken as a scroll.
 */
FlightCardHandles flight_card_create(lv_obj_t* parent) {
    const Metrics& m = metrics();
    FlightCardHandles card{};
    card.root = lv_obj_create(parent);
    lv_obj_set_size(card.root, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(card.root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card.root, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_bg_color(card.root, lv_color_hex(theme::kBackground), 0);
    lv_obj_set_style_text_color(card.root, lv_color_hex(theme::kText), 0);  // inherited by labels
    lv_obj_set_style_border_width(card.root, 0, 0);
    lv_obj_set_style_radius(card.root, 0, 0);
    lv_obj_set_style_pad_all(card.root, m.pad, 0);
    lv_obj_set_style_pad_row(card.root, m.gap, 0);
    lv_obj_remove_flag(card.root, LV_OBJ_FLAG_SCROLLABLE);

    // Creation order is display order, top to bottom.
    build_header(card);
    build_route(card);
    build_stats(card);
    build_details(card);
    build_bottom(card);

    // Work out the sizes now. Until then the one-line labels are zero wide, and text set before
    // the first screen refresh would be cut down to "...".
    lv_obj_update_layout(card.root);
    return card;
}

/**
 * @brief Sets the location name, limiting it to the space between gear and hint. See
 *        flight_card.h.
 */
void flight_card_set_location(const FlightCardHandles& card, const char* name) {
    const Metrics& m = metrics();
    // The name is centred, so it may use the screen minus twice the wider side item (the gear
    // or the hint), minus the pin and some air.
    lv_point_t hint_size;
    lv_text_get_size(&hint_size, strings::kTapForNext, m.small_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t side = LV_MAX(hint_size.x, 2 * button_width(m) + m.gap);  // gear and moon
    const int32_t pin = lv_font_get_line_height(m.small_font);
    const int32_t room = lv_display_get_horizontal_resolution(nullptr) - 2 * (m.pad + side + m.gap * 2) - pin - m.gap;

    lv_point_t name_size;
    lv_text_get_size(&name_size, name, m.small_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    limit_to_one_line(card.location, LV_MIN(name_size.x, room));  // as narrow as the text, so it centres
    lv_obj_update_layout(card.root);
    lv_label_set_text(card.location, name);
}

/** See flight_card.h. */
void flight_card_set_units(FlightCardHandles& card, bool miles) { card.miles = miles; }

/** See flight_card.h. */
void flight_card_set_warning(FlightCardHandles& card, const char* text) {
    card.warning = text[0] != '\0' ? text : nullptr;
    if (lv_label_get_text(card.hint)[0] != '\0') {  // blank on the empty card: leave it so
        show_hint(card);
    }
}

/**
 * @brief Fills every row from one flight. See flight_card.h.
 */
void flight_card_show(const FlightCardHandles& card, const Flight& flight, double distance_km,
                      double bearing_deg, size_t index, size_t count) {
    set_flight_rows_visible(card, true);  // the empty state may have hidden them

    lv_label_set_text(card.callsign, flight.callsign[0] != '\0' ? flight.callsign : strings::kNoCallsign);
    show_airline(card.airline, flight);
    show_badge(card, distance_km, bearing_deg);
    show_route(card, flight);
    set_visible(card.reindeer, false);  // Santa's card may have been up

    set_number(card.altitude, flight.baro_altitude_m * units::kFeetPerMetre, strings::kAltitudeFmt,
               strings::kAltitudeUnknown);
    set_number(card.speed, flight.velocity_mps * units::kKnotsPerMps, strings::kSpeedFmt,
               strings::kSpeedUnknown);
    show_heading(card, flight.heading_deg);

    lv_label_set_text(card.aircraft, flight.aircraft.type);
    char text[kLineSize];
    // People count from 1, so card index 0 is shown as "1 / n".
    snprintf(text, sizeof(text), strings::kCardPositionFmt, static_cast<unsigned>(index + 1),
             static_cast<unsigned>(count));
    lv_label_set_text(card.position, text);
    show_hint(card);
}

/** Fills the card with the sleigh. See flight_card.h. */
void flight_card_show_santa(const FlightCardHandles& card, const SantaStatus& status, const char* home,
                            size_t index, size_t count) {
    const bool back = status.leg == SantaLeg::kOutbound;
    Flight sleigh{};
    snprintf(sleigh.callsign, sizeof(sleigh.callsign), "%s", strings::kSantaCallsign);
    snprintf(sleigh.route.airline, sizeof(sleigh.route.airline), "%s", strings::kSantaAirline);
    sleigh.route.checked = true;
    sleigh.route.known = true;  // no airport positions, so nothing checks the route
    sleigh.baro_altitude_m = static_cast<float>(status.altitude_ft / units::kFeetPerMetre);
    sleigh.velocity_mps = static_cast<float>(status.speed_mph * kMpsPerMph);
    sleigh.heading_deg = back ? 0.0f : 180.0f;  // north, or south from the Pole

    // The sleigh is always somewhere due north of home.
    flight_card_show(card, sleigh, status.from_home_km, 0.0, index, count);

    // Codes of its own: "HOME" is longer than an airport code.
    lv_label_set_text(card.origin, back ? home : strings::kNorthPoleCode);
    lv_label_set_text(card.destination, back ? strings::kNorthPoleCode : home);
    lv_label_set_text(card.aircraft, strings::kSantaAircraft);
    set_visible(card.plane, false);
    set_visible(card.reindeer, true);
    set_visible(card.origin, true);  // the route is made up, so show it whatever the checks said
    set_visible(card.destination, true);
    set_visible(card.route_unknown, false);
}

/**
 * @brief Shows the "no flights" state. See flight_card.h.
 */
void flight_card_show_empty(const FlightCardHandles& card, const char* message) {
    set_flight_rows_visible(card, false);
    lv_label_set_text(card.callsign, message);
    lv_label_set_text(card.airline, "");
    lv_label_set_text(card.hint, "");
}
