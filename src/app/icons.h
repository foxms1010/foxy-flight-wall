// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file icons.h
 * @brief Small icons: the plane and heading arrow drawn with lines, the map pin filled.
 *
 * LVGL's built-in fonts have no plane or pin symbol, and rotating text or images costs memory,
 * so the plane and arrow are each one polyline: the *_outline() functions compute the points
 * (pure math, so they can be tested); icon_create() and icon_set_points() put them on screen.
 * The pin is a filled shape, drawn by the widget from pin_create(), because an outline that
 * small reads as a diamond.
 */
#pragma once

#include <lvgl.h>

#include <cstddef>  // size_t
#include <cstdint>  // int32_t

namespace icons {

constexpr size_t kArrowPoints = 5;   ///< Points in the arrow: tail, tip, barb, tip, barb.
constexpr size_t kArrowTail = 0;     ///< Index of the arrow's tail.
constexpr size_t kArrowTip = 1;      ///< Index of the arrow's tip.
constexpr size_t kPlanePoints = 19;  ///< Points in the plane outline (first repeated at the end).

/** Most points any icon uses; icon_create() reserves room for this many. */
constexpr size_t kMaxPoints = kPlanePoints;

/**
 * @brief An arrow pointing along a compass heading, centred in a square.
 *
 * @param heading_deg  Degrees clockwise from north; 0 points up, 90 points right.
 * @param size         Side of the square, in pixels.
 * @param out          Receives the points, all within [0, size].
 */
void arrow_outline(double heading_deg, int32_t size, lv_point_precise_t (&out)[kArrowPoints]);

/**
 * @brief A plane seen from above, flying to the right.
 *
 * @param size  Side of the square, in pixels.
 * @param out   Receives the points, all within [0, size].
 */
void plane_outline(int32_t size, lv_point_precise_t (&out)[kPlanePoints]);

/** The parts of a map pin: a round head with a hole, over a point. */
struct PinShape {
    lv_point_precise_t head;   ///< Centre of the head (and of the hole).
    int32_t head_radius;       ///< Radius of the head.
    lv_point_precise_t left;   ///< Where the left side leaves the head.
    lv_point_precise_t right;  ///< Where the right side leaves the head.
    lv_point_precise_t tip;    ///< The point at the bottom.
    int32_t hole_radius;       ///< Radius of the hole.
};

/**
 * @brief Works out a pin's parts.
 *
 * @param size  Side of the square it fills, in pixels.
 * @return The parts, within [0, size].
 */
PinShape pin_shape(int32_t size);

/**
 * @brief Creates a map pin.
 *
 * @param parent      Object to add it to.
 * @param size        Side of the square, in pixels.
 * @param color       Pin colour, 0xRRGGBB.
 * @param hole_color  Colour seen through the hole, normally the background.
 * @return The pin.
 */
lv_obj_t* pin_create(lv_obj_t* parent, int32_t size, uint32_t color, uint32_t hole_color);

/**
 * @brief Creates an empty icon: a square line widget that keeps its own copy of its points.
 *
 * lv_line only remembers a pointer to the points, so they are allocated here and freed when
 * the widget is deleted.
 *
 * @param parent  Object to add it to.
 * @param size    Side of the square, in pixels.
 * @param width   Line thickness, in pixels.
 * @param color   Line colour, 0xRRGGBB.
 * @return The icon; draws nothing until icon_set_points() is called.
 */
lv_obj_t* icon_create(lv_obj_t* parent, int32_t size, int32_t width, uint32_t color);

/**
 * @brief Gives an icon its shape, or a new one.
 *
 * @param icon    Icon from icon_create().
 * @param points  Points to copy.
 * @param count   Number of points; anything above kMaxPoints is ignored.
 */
void icon_set_points(lv_obj_t* icon, const lv_point_precise_t* points, size_t count);

}  // namespace icons
