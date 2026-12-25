// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file icons.cpp
 * @brief Line-drawn icons. See icons.h.
 */
#include "app/icons.h"

#include <cmath>  // std::sin, std::cos, std::sqrt

namespace icons {
namespace {

/** A point of a shape drawn on a 1 x 1 square: (0, 0) top left, (1, 1) bottom right. */
struct UnitPoint {
    float x;  ///< Across, 0 to 1.
    float y;  ///< Down, 0 to 1.
};

/** Plane pointing right: nose, upper wing, upper tail, then the mirror image back to the nose. */
constexpr UnitPoint kPlaneShape[kPlanePoints] = {
    {1.00f, 0.50f}, {0.86f, 0.41f}, {0.64f, 0.41f}, {0.42f, 0.04f}, {0.28f, 0.04f},
    {0.40f, 0.41f}, {0.18f, 0.41f}, {0.08f, 0.24f}, {0.00f, 0.24f}, {0.07f, 0.50f},
    {0.00f, 0.76f}, {0.08f, 0.76f}, {0.18f, 0.59f}, {0.40f, 0.59f}, {0.28f, 0.96f},
    {0.42f, 0.96f}, {0.64f, 0.59f}, {0.86f, 0.59f}, {1.00f, 0.50f},
};

// The pin, as shares of its square. The sides are tangents from the tip to the head.
constexpr float kPinHeadY = 0.38f;       ///< Height of the head's centre.
constexpr float kPinHeadRadius = 0.36f;  ///< Head radius.
constexpr float kPinHoleRadius = 0.14f;  ///< Hole radius.

/** Arrow pointing north, relative to the middle of the square (y grows downwards). */
constexpr UnitPoint kArrowShape[kArrowPoints] = {
    {0.00f, 0.45f},    // tail
    {0.00f, -0.45f},   // tip
    {-0.28f, -0.12f},  // left barb
    {0.00f, -0.45f},   // back to the tip
    {0.28f, -0.12f},   // right barb
};

constexpr double kPi = 3.14159265358979323846;  ///< M_PI isn't standard C++.

/**
 * @brief Stretches a unit-square shape to a size in pixels.
 *
 * @param shape  Points on the unit square.
 * @param count  Number of points.
 * @param size   Side of the target square.
 * @param out    Receives @p count scaled points.
 */
void scale(const UnitPoint* shape, size_t count, int32_t size, lv_point_precise_t* out) {
    for (size_t i = 0; i < count; ++i) {
        out[i].x = static_cast<lv_value_precise_t>(shape[i].x * size);
        out[i].y = static_cast<lv_value_precise_t>(shape[i].y * size);
    }
}

/**
 * @brief Frees an icon's points when LVGL deletes the icon.
 *
 * @param e  Delete event; its user data is the point array.
 */
void free_points(lv_event_t* e) {
    lv_free(lv_event_get_user_data(e));
}

/**
 * @brief Fills a circle in the current draw layer.
 *
 * @param layer   Where to draw.
 * @param x       Centre, screen coordinates.
 * @param y       Centre, screen coordinates.
 * @param radius  Radius in pixels.
 * @param color   Colour.
 */
void fill_circle(lv_layer_t* layer, int32_t x, int32_t y, int32_t radius, lv_color_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.radius = LV_RADIUS_CIRCLE;
    const lv_area_t area{x - radius, y - radius, x + radius, y + radius};
    lv_draw_rect(layer, &dsc, &area);
}

/**
 * @brief Draws a pin: head, then the point below it, then the hole.
 *
 * The colours are kept in the object's styles (text colour for the pin, background colour
 * for the hole), so nothing extra is allocated.
 *
 * @param e  Draw event of the pin object.
 */
void draw_pin(lv_event_t* e) {
    lv_obj_t* pin = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    lv_area_t at;
    lv_obj_get_coords(pin, &at);
    const PinShape shape = pin_shape(lv_area_get_width(&at));
    const lv_color_t color = lv_obj_get_style_text_color(pin, LV_PART_MAIN);
    const int32_t head_x = at.x1 + static_cast<int32_t>(shape.head.x);
    const int32_t head_y = at.y1 + static_cast<int32_t>(shape.head.y);

    fill_circle(layer, head_x, head_y, shape.head_radius, color);

    lv_draw_triangle_dsc_t point;
    lv_draw_triangle_dsc_init(&point);
    point.bg_color = color;
    point.bg_opa = LV_OPA_COVER;
    const lv_point_precise_t corners[] = {shape.left, shape.right, shape.tip};
    for (size_t i = 0; i < 3; ++i) {
        point.p[i].x = corners[i].x + static_cast<lv_value_precise_t>(at.x1);
        point.p[i].y = corners[i].y + static_cast<lv_value_precise_t>(at.y1);
    }
    lv_draw_triangle(layer, &point);

    fill_circle(layer, head_x, head_y, shape.hole_radius, lv_obj_get_style_bg_color(pin, LV_PART_MAIN));
}

/**
 * @brief Fills the plane under its outline.
 *
 * @param e  Draw event of the plane icon.
 */
void draw_plane_fill(lv_event_t* e) {
    lv_obj_t* icon = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    const auto* points = static_cast<const lv_point_precise_t*>(lv_obj_get_user_data(icon));
    if (points == nullptr) {
        return;
    }
    lv_area_t at;
    lv_obj_get_coords(icon, &at);
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.bg_color = lv_obj_get_style_bg_color(icon, LV_PART_MAIN);  // never painted by the line itself
    dsc.bg_opa = LV_OPA_COVER;
    lv_draw_line_dsc_t seam;  // neighbouring triangles leave hairline gaps, so their edges are drawn too
    lv_draw_line_dsc_init(&seam);
    seam.color = dsc.bg_color;
    seam.width = 2;
    for (const auto& corners : kPlaneTriangles) {
        for (size_t i = 0; i < 3; ++i) {
            dsc.p[i].x = points[corners[i]].x + static_cast<lv_value_precise_t>(at.x1);
            dsc.p[i].y = points[corners[i]].y + static_cast<lv_value_precise_t>(at.y1);
        }
        lv_draw_triangle(lv_event_get_layer(e), &dsc);
        for (size_t i = 0; i < 3; ++i) {
            seam.p1 = dsc.p[i];
            seam.p2 = dsc.p[(i + 1) % 3];
            lv_draw_line(lv_event_get_layer(e), &seam);
        }
    }
}

}  // namespace

/** @brief Computes the pin's parts. See icons.h. */
PinShape pin_shape(int32_t size) {
    const float s = static_cast<float>(size);
    const float head_radius = kPinHeadRadius * s;
    const float drop = s - kPinHeadY * s;  // from the head's centre down to the tip
    const float cosine = head_radius / drop;           // of the angle, from straight down, at which
    const float sine = std::sqrt(1.0f - cosine * cosine);  // a line from the tip touches the head
    const float middle = 0.5f * s;
    const float side_y = kPinHeadY * s + head_radius * cosine;
    const auto at = [](float x, float y) {
        return lv_point_precise_t{static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y)};
    };
    return PinShape{at(middle, kPinHeadY * s),
                    static_cast<int32_t>(head_radius + 0.5f),
                    at(middle - head_radius * sine, side_y),
                    at(middle + head_radius * sine, side_y),
                    at(middle, s),
                    static_cast<int32_t>(kPinHoleRadius * s + 0.5f)};
}

/** @brief Builds the pin widget. See icons.h. */
lv_obj_t* pin_create(lv_obj_t* parent, int32_t size, uint32_t color, uint32_t hole_color) {
    lv_obj_t* pin = lv_obj_create(parent);
    lv_obj_remove_style_all(pin);  // only what draw_pin() paints
    lv_obj_set_size(pin, size, size);
    lv_obj_set_style_text_color(pin, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(pin, lv_color_hex(hole_color), 0);
    lv_obj_remove_flag(pin, LV_OBJ_FLAG_CLICKABLE);  // taps fall through to the card
    lv_obj_remove_flag(pin, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(pin, draw_pin, LV_EVENT_DRAW_MAIN, nullptr);
    return pin;
}

/** @brief Rotates the north-pointing arrow about the middle of the square. See icons.h. */
void arrow_outline(double heading_deg, int32_t size, lv_point_precise_t (&out)[kArrowPoints]) {
    const double angle = heading_deg * kPi / 180.0;
    const double s = std::sin(angle);
    const double c = std::cos(angle);
    for (size_t i = 0; i < kArrowPoints; ++i) {
        // Clockwise rotation on screen, where y points down.
        const double x = kArrowShape[i].x * c - kArrowShape[i].y * s;
        const double y = kArrowShape[i].x * s + kArrowShape[i].y * c;
        out[i].x = static_cast<lv_value_precise_t>((x + 0.5) * size);  // 0.5: move to the middle
        out[i].y = static_cast<lv_value_precise_t>((y + 0.5) * size);
    }
}

/** @brief Scales the plane shape. See icons.h. */
void plane_outline(int32_t size, lv_point_precise_t (&out)[kPlanePoints]) {
    scale(kPlaneShape, kPlanePoints, size, out);
}

/** @brief Builds the line widget and its point storage. See icons.h. */
lv_obj_t* icon_create(lv_obj_t* parent, int32_t size, int32_t width, uint32_t color) {
    lv_obj_t* line = lv_line_create(parent);
    lv_obj_set_size(line, size, size);  // fixed, so a rotating arrow doesn't move its neighbours
    lv_obj_set_style_line_width(line, width, 0);
    lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);  // taps fall through to the card

    void* points = lv_malloc_zeroed(kMaxPoints * sizeof(lv_point_precise_t));
    lv_obj_set_user_data(line, points);
    lv_obj_add_event_cb(line, free_points, LV_EVENT_DELETE, points);
    return line;
}

/** @brief Copies the points into the icon's own storage and redraws. See icons.h. */
void icon_set_points(lv_obj_t* icon, const lv_point_precise_t* points, size_t count) {
    auto* storage = static_cast<lv_point_precise_t*>(lv_obj_get_user_data(icon));
    if (storage == nullptr) {
        return;  // out of memory when it was created: show no icon rather than crash
    }
    if (count > kMaxPoints) {
        count = kMaxPoints;
    }
    for (size_t i = 0; i < count; ++i) {
        storage[i] = points[i];
    }
    lv_line_set_points(icon, storage, static_cast<uint32_t>(count));
    lv_obj_invalidate(icon);  // same pointer as before, so make sure it is redrawn
}

/** @brief Adds the fill to the icon's drawing. See icons.h. */
void icon_fill_plane(lv_obj_t* icon, uint32_t color) {
    lv_obj_set_style_bg_color(icon, lv_color_hex(color), 0);
    // PREPROCESS: before the line draws itself, so the outline stays on top.
    const auto before_the_line = static_cast<lv_event_code_t>(LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS);
    lv_obj_add_event_cb(icon, draw_plane_fill, before_the_line, nullptr);
}

/** @brief Draws the reindeer from strokes on a 100 by 72 grid. See icons.h. */
lv_obj_t* reindeer_create(lv_obj_t* parent, int32_t height, int32_t width, uint32_t color, uint32_t nose_color) {
    // Each stroke ends with {-1, -1}. The first is the body: one closed outline, leaping.
    static const int8_t kStrokes[][2] = {
        {9, 24},  {17, 29}, {30, 31}, {50, 31}, {60, 25}, {66, 16}, {74, 13}, {85, 19}, {94, 23}, {93, 28},
        {82, 29}, {75, 29}, {71, 36}, {69, 43}, {77, 47}, {89, 46}, {97, 55}, {92, 58}, {85, 52}, {72, 54},
        {62, 49}, {50, 50}, {38, 48}, {30, 53}, {19, 63}, {8, 69},  {5, 65},  {15, 58}, {21, 49}, {22, 44},
        {15, 38}, {14, 31}, {9, 24},  {-1, -1},
        {68, 15}, {63, 8},  {53, 5},  {50, 1},  {-1, -1},  // antlers, each with a tine
        {63, 8},  {64, 0},  {-1, -1},
        {73, 13}, {76, 5},  {86, 3},  {90, 0},  {-1, -1},
        {76, 5},  {73, 0},  {-1, -1},
        {66, 17}, {58, 15}, {64, 22}, {-1, -1},            // ear
        {65, 50}, {71, 62}, {82, 67}, {-1, -1},            // far foreleg
        {35, 49}, {32, 60}, {21, 71}, {-1, -1},            // far hind leg
        {79, 19}, {80, 19}, {-1, -1},                      // eye
    };
    constexpr size_t kCount = sizeof(kStrokes) / sizeof(kStrokes[0]);
    const int32_t tall = height * 13 / 10;  // the drawing is 72 units high
    const auto px = [tall](int32_t units) { return units * tall / 72; };

    lv_obj_t* deer = lv_obj_create(parent);
    lv_obj_remove_style_all(deer);
    lv_obj_set_size(deer, px(100) + 2 * width, px(72) + 2 * width);
    lv_obj_remove_flag(deer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(deer, LV_OBJ_FLAG_SCROLLABLE);

    auto* points = static_cast<lv_point_precise_t*>(lv_malloc(kCount * sizeof(lv_point_precise_t)));
    if (points == nullptr) {
        return deer;  // out of memory: an empty space rather than a crash
    }
    lv_obj_add_event_cb(deer, free_points, LV_EVENT_DELETE, points);
    size_t start = 0;
    for (size_t i = 0; i < kCount; ++i) {
        if (kStrokes[i][0] < 0) {  // end of a stroke: give it a line of its own
            lv_obj_t* line = lv_line_create(deer);
            lv_line_set_points(line, points + start, static_cast<uint32_t>(i - start));
            lv_obj_set_style_line_width(line, width, 0);
            lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
            lv_obj_set_style_line_rounded(line, true, 0);
            lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);
            start = i + 1;
            continue;
        }
        points[i].x = static_cast<lv_value_precise_t>(px(kStrokes[i][0]) + width);
        points[i].y = static_cast<lv_value_precise_t>(px(kStrokes[i][1]) + width);
    }

    const int32_t nose = px(13);
    lv_obj_t* dot = lv_obj_create(deer);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, nose, nose);
    lv_obj_set_pos(dot, px(94) + width - nose / 2, px(25) + width - nose / 2);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(nose_color), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    return deer;
}

}  // namespace icons
