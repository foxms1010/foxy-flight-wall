// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file greeting.cpp
 * @brief Builds and animates the Christmas greeting. See greeting.h.
 */
#include "app/greeting.h"

#include <cmath>  // std::sin, std::cos, std::atan2, std::hypot

#include "app/icons.h"
#include "app/script_fonts.h"
#include "app/strings.h"
#include "app/theme.h"

namespace {

/** Display height, in pixels, from which the larger fonts and shapes are used. */
constexpr int32_t kLargeHeight = 400;

/** Sizes that differ between the small and large screens, in pixels. */
struct Metrics {
    const lv_font_t* title_font;  ///< The message.
    const lv_font_t* date_font;   ///< The date.
    const lv_font_t* from_font;   ///< The sign-off.
    int32_t plane_size;           ///< Length of the plane at mid distance.
    int32_t line_width;           ///< Plane outline.
    int32_t flake;                ///< Snowflake diameter.
    int32_t light;                ///< Tree light diameter, and the plane's nose.
    int32_t title_y;              ///< Top of the message.
    int32_t date_y;               ///< Top of the date.
    int32_t bottom;               ///< Gap under the sign-off.
};

constexpr Metrics kSmall{&font_script_27, &font_script_16, &font_script_17, 24, 2, 4, 7, 2, 35, 2};
constexpr Metrics kLarge{&font_script_67, &font_script_32, &font_script_37, 48, 4, 7, 14, 4, 80, 4};

/** @return The sizes for a display @p height pixels tall. */
const Metrics& metrics_for(int32_t height) { return height >= kLargeHeight ? kLarge : kSmall; }

/** @return Diameter of the plane's red nose. */
int32_t nose_size(const Metrics& m) { return m.light * 4 / 3; }

/** @return Side of the square the plane turns in: room for it at full size, pointing any way. */
int32_t plane_box(const Metrics& m) { return m.plane_size * 7 / 4; }

// The tree, as shares of the screen height (and widths as shares of it too, to keep its shape).
constexpr float kTreeTop = 0.30f;     ///< Tip of the tree.
constexpr float kTreeBottom = 0.74f;  ///< Bottom of the lowest branches.
constexpr float kTrunkBottom = 0.80f; ///< Foot of the trunk.

// The plane's lap, as shares of the screen height.
constexpr float kOrbitMiddleY = 0.53f;  ///< Height of the oval's centre, in the tree.
constexpr float kOrbitReachX = 0.62f;   ///< From the centre to the top right end: across.
constexpr float kOrbitReachY = 0.23f;   ///< And up.
constexpr float kOrbitDepth = 0.11f;    ///< Half the oval's width.
constexpr float kOrbitMidScale = 0.85f; ///< Size at the middle distance.
constexpr float kOrbitZoom = 0.52f;     ///< How much bigger when nearest, and smaller when farthest.
constexpr float kOrbitTilt = 0.6f;      ///< How much the right end leans away, so it shrinks as it turns there.
constexpr float kPi = 3.14159265f;      ///< M_PI isn't standard C++.

/** One layer of branches: a triangle's top and bottom, and half its width. */
struct Tier {
    float top, bottom, half_width;
};

constexpr Tier kTiers[] = {{0.30f, 0.50f, 0.11f}, {0.39f, 0.62f, 0.16f}, {0.49f, kTreeBottom, 0.21f}};

/** Where each light hangs: offset from the middle and height, both as shares of the height. */
struct Spot {
    float x, y;
};

constexpr Spot kLightSpots[greeting_cfg::kLights] = {
    {-0.02f, 0.41f}, {0.04f, 0.47f},  {-0.07f, 0.54f}, {0.03f, 0.57f}, {0.09f, 0.60f},
    {-0.13f, 0.70f}, {-0.04f, 0.66f}, {0.05f, 0.71f},  {0.14f, 0.69f},
};

constexpr uint32_t kLightColors[] = {theme::kLightRed, theme::kLightGold, theme::kLightBlue};
constexpr size_t kLightColorCount = sizeof(kLightColors) / sizeof(kLightColors[0]);

/**
 * @brief Fills a triangle in the current draw layer.
 *
 * @param layer  Where to draw.
 * @param x0     First corner, screen coordinates.
 * @param y0     First corner.
 * @param x1     Second corner.
 * @param y1     Second corner.
 * @param x2     Third corner.
 * @param y2     Third corner.
 * @param color  Colour, 0xRRGGBB.
 */
void fill_triangle(lv_layer_t* layer, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                   uint32_t color) {
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.p[0] = {static_cast<lv_value_precise_t>(x0), static_cast<lv_value_precise_t>(y0)};
    dsc.p[1] = {static_cast<lv_value_precise_t>(x1), static_cast<lv_value_precise_t>(y1)};
    dsc.p[2] = {static_cast<lv_value_precise_t>(x2), static_cast<lv_value_precise_t>(y2)};
    lv_draw_triangle(layer, &dsc);
}

/**
 * @brief Draws the trunk, the branches and the star. Drawn rather than stored as an image, so
 *        it costs no memory and fits either screen.
 *
 * @param e  Draw event of the tree object, which covers the whole screen.
 */
void draw_tree(lv_event_t* e) {
    lv_obj_t* tree = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    lv_area_t at;
    lv_obj_get_coords(tree, &at);
    const float h = static_cast<float>(lv_area_get_height(&at));
    const int32_t middle = at.x1 + lv_area_get_width(&at) / 2;
    const auto y = [&](float share) { return at.y1 + static_cast<int32_t>(share * h); };

    lv_draw_rect_dsc_t trunk;
    lv_draw_rect_dsc_init(&trunk);
    trunk.bg_color = lv_color_hex(theme::kTrunk);
    const int32_t half_trunk = static_cast<int32_t>(0.03f * h);
    const lv_area_t trunk_area{middle - half_trunk, y(kTreeBottom) - 2, middle + half_trunk, y(kTrunkBottom)};
    lv_draw_rect(layer, &trunk, &trunk_area);

    for (const Tier& tier : kTiers) {
        const int32_t half = static_cast<int32_t>(tier.half_width * h);
        fill_triangle(layer, middle, y(tier.top), middle - half, y(tier.bottom), middle + half, y(tier.bottom),
                      theme::kTree);
    }

    // The star: two overlapping triangles centred on the tip.
    const int32_t r = static_cast<int32_t>(0.04f * h);
    const int32_t cy = y(kTreeTop);
    fill_triangle(layer, middle, cy - r, middle - r, cy + r / 2, middle + r, cy + r / 2, theme::kLightGold);
    fill_triangle(layer, middle, cy + r, middle - r, cy - r / 2, middle + r, cy - r / 2, theme::kLightGold);
}

/**
 * @brief Creates a filled circle.
 *
 * @param parent    Object to add it to.
 * @param diameter  In pixels.
 * @param color     0xRRGGBB.
 * @return The dot.
 */
lv_obj_t* add_dot(lv_obj_t* parent, int32_t diameter, uint32_t color) {
    lv_obj_t* dot = lv_obj_create(parent);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, diameter, diameter);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);  // taps go to the screen
    return dot;
}

/**
 * @brief Draws the plane pointing the way it flies, at its size for that distance.
 *
 * @param g   The greeting.
 * @param m   Sizes.
 * @param at  Where it is.
 */
void place_plane(const GreetingHandles& g, const Metrics& m, const OrbitPoint& at) {
    const int32_t size = static_cast<int32_t>(m.plane_size * at.scale);
    const float middle = plane_box(m) / 2.0f;
    const float c = std::cos(at.heading_rad);
    const float s = std::sin(at.heading_rad);
    lv_point_precise_t points[icons::kPlanePoints];
    icons::plane_outline(size, points);  // pointing right, in a size x size square
    for (lv_point_precise_t& point : points) {
        const float x = static_cast<float>(point.x) - size / 2.0f;  // turn about the middle
        const float y = static_cast<float>(point.y) - size / 2.0f;
        point.x = static_cast<lv_value_precise_t>(middle + x * c - y * s);
        point.y = static_cast<lv_value_precise_t>(middle + x * s + y * c);
    }
    icons::icon_set_points(g.body, points, icons::kPlanePoints);
    const int32_t line = static_cast<int32_t>(m.line_width * at.scale + 0.5f);  // thinner when far
    lv_obj_set_style_line_width(g.body, line > 0 ? line : 1, 0);
    const int32_t nose = static_cast<int32_t>(nose_size(m) * at.scale + 0.5f);
    lv_obj_set_size(g.nose, nose, nose);
    lv_obj_set_pos(g.nose, static_cast<int32_t>(middle + c * size / 2.0f) - nose / 2,
                   static_cast<int32_t>(middle + s * size / 2.0f) - nose / 2);
    lv_obj_set_pos(g.plane, at.x - plane_box(m) / 2, at.y - plane_box(m) / 2);

    // Behind the tree it is drawn first; in front, after everything but the three labels.
    const int32_t wanted = at.in_front ? static_cast<int32_t>(lv_obj_get_child_count(g.screen)) - 4 : 0;
    if (static_cast<int32_t>(lv_obj_get_index(g.plane)) != wanted) {
        lv_obj_move_to_index(g.plane, wanted);
    }
}

/**
 * @brief Creates a centred line (or wrapped lines) of text.
 *
 * @param parent  Screen to add it to.
 * @param text    Text that outlives the screen.
 * @param font    Font.
 * @param color   0xRRGGBB.
 * @return The label.
 */
lv_obj_t* add_text(lv_obj_t* parent, const char* text, const lv_font_t* font, uint32_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text_static(label, text);
    lv_obj_set_width(label, lv_pct(100));  // long names wrap onto a second line on a small screen
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

}  // namespace

/** @brief Builds the screen. See greeting.h. */
GreetingHandles greeting_create(const GreetingText& text) {
    GreetingHandles g{};
    const int32_t width = lv_display_get_horizontal_resolution(nullptr);
    const int32_t height = lv_display_get_vertical_resolution(nullptr);
    const Metrics& m = metrics_for(height);

    g.screen = lv_obj_create(nullptr);
    lv_obj_remove_style_all(g.screen);
    lv_obj_set_style_bg_color(g.screen, lv_color_hex(theme::kBackground), 0);
    lv_obj_set_style_bg_opa(g.screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(g.screen, LV_OBJ_FLAG_SCROLLABLE);

    g.tree = lv_obj_create(g.screen);
    lv_obj_remove_style_all(g.tree);
    lv_obj_set_size(g.tree, width, height);
    lv_obj_remove_flag(g.tree, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g.tree, draw_tree, LV_EVENT_DRAW_MAIN, nullptr);

    for (size_t i = 0; i < greeting_cfg::kLights; ++i) {
        g.lights[i] = add_dot(g.screen, m.light, kLightColors[i % kLightColorCount]);
        lv_obj_set_pos(g.lights[i], width / 2 + static_cast<int32_t>(kLightSpots[i].x * height) - m.light / 2,
                       static_cast<int32_t>(kLightSpots[i].y * height) - m.light / 2);
    }
    for (size_t i = 0; i < greeting_cfg::kFlakes; ++i) {  // before the text, so snow falls behind it
        g.flakes[i] = add_dot(g.screen, m.flake, theme::kText);
    }

    // The plane and its nose travel together in one see-through box.
    g.plane = lv_obj_create(g.screen);
    lv_obj_remove_style_all(g.plane);
    lv_obj_set_size(g.plane, plane_box(m), plane_box(m));
    lv_obj_remove_flag(g.plane, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(g.plane, LV_OBJ_FLAG_SCROLLABLE);
    g.body = icons::icon_create(g.plane, plane_box(m), m.line_width, theme::kAccent);
    icons::icon_fill_plane(g.body, theme::kBackground);  // so the tree lights don't show through
    g.nose = add_dot(g.plane, nose_size(m), theme::kLightRed);  // Rudolph's, bigger than a tree light

    lv_obj_t* title = add_text(g.screen, text.title, m.title_font, theme::kLightGold);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, m.title_y);
    lv_obj_t* date = add_text(g.screen, strings::kGreetingDate, m.date_font, theme::kMuted);
    lv_obj_align(date, LV_ALIGN_TOP_MID, 0, m.date_y);
    lv_obj_t* from = add_text(g.screen, text.from, m.from_font, theme::kText);
    lv_obj_align(from, LV_ALIGN_BOTTOM_MID, 0, -m.bottom);

    greeting_animate(g, 0);
    return g;
}

/** @brief Places everything that moves. See greeting.h. */
void greeting_animate(const GreetingHandles& g, uint32_t elapsed_ms) {
    const int32_t width = lv_display_get_horizontal_resolution(nullptr);
    const int32_t height = lv_display_get_vertical_resolution(nullptr);

    for (size_t i = 0; i < greeting_cfg::kFlakes; ++i) {
        // Each flake has its own column, starting height and speed (pixels per second).
        const uint32_t x = static_cast<uint32_t>((2 * i + 1) * width / (2 * greeting_cfg::kFlakes));
        const uint32_t speed = static_cast<uint32_t>(height) / 12 + (i * 5) % 17;
        const uint32_t y = static_cast<uint32_t>((i * 97) % height) + elapsed_ms * speed / 1000;
        const int32_t sway = static_cast<int32_t>((elapsed_ms / 400 + i) % 4) - 1;  // a little drift
        lv_obj_set_pos(g.flakes[i], static_cast<int32_t>(x) + sway, static_cast<int32_t>(y % height));
    }

    for (size_t i = 0; i < greeting_cfg::kLights; ++i) {
        const size_t color = (i + elapsed_ms / greeting_cfg::kBlinkMs) % kLightColorCount;
        const lv_color_t wanted = lv_color_hex(kLightColors[color]);
        if (!lv_color_eq(lv_obj_get_style_bg_color(g.lights[i], LV_PART_MAIN), wanted)) {  // redraw only on change
            lv_obj_set_style_bg_color(g.lights[i], wanted, 0);
        }
    }

    place_plane(g, metrics_for(height), greeting_orbit(elapsed_ms, width, height));
}

/** @brief A tilted ellipse, flown from its lower left end. See greeting.h. */
OrbitPoint greeting_orbit(uint32_t elapsed_ms, int32_t width, int32_t height) {
    const float phase = static_cast<float>(elapsed_ms % greeting_cfg::kOrbitMs) / greeting_cfg::kOrbitMs;
    const float t = kPi + 2.0f * kPi * phase;  // starting half way round puts us at the left end
    const float ax = kOrbitReachX * height;    // the long axis, pointing up and to the right
    const float ay = -kOrbitReachY * height;
    const float length = std::hypot(ax, ay);
    const float bx = -ay / length * kOrbitDepth * height;  // the short axis, pointing down
    const float by = ax / length * kOrbitDepth * height;

    OrbitPoint at;
    at.x = static_cast<int32_t>(width / 2.0f + std::cos(t) * ax - std::sin(t) * bx);
    at.y = static_cast<int32_t>(kOrbitMiddleY * height + std::cos(t) * ay - std::sin(t) * by);
    at.heading_rad = std::atan2(-std::sin(t) * ay - std::cos(t) * by, -std::sin(t) * ax - std::cos(t) * bx);
    const float nearness = (-std::sin(t) - kOrbitTilt * std::cos(t)) / std::hypot(1.0f, kOrbitTilt);  // -1 to 1
    at.scale = kOrbitMidScale + kOrbitZoom * nearness;
    at.in_front = phase < 0.5f;
    return at;
}

/** @brief Minimum time and an answer, or the maximum time. See greeting.h. */
bool greeting_done(uint32_t elapsed_ms, bool answered) {
    return elapsed_ms >= greeting_cfg::kMaxShowMs || (answered && elapsed_ms >= greeting_cfg::kMinShowMs);
}
