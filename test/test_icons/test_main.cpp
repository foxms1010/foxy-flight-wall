// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for icons.h: the heading arrow points the right way, and every icon
 *        stays inside its box.
 */
#include <lvgl.h>
#include <unity.h>

#include <cmath>             // std::sqrt
#include <initializer_list>  // braced-list for

#include "app/icons.h"

/** Box size used for the outlines, in pixels. */
constexpr int32_t kSize = 100;

void setUp() {}
void tearDown() {}

/** Asserts that every point lies inside the kSize x kSize box. */
static void assert_inside(const lv_point_precise_t* points, size_t count) {
    TEST_ASSERT_TRUE(count >= 2);
    for (size_t i = 0; i < count; ++i) {
        TEST_ASSERT_TRUE(points[i].x >= 0 && points[i].x <= kSize);
        TEST_ASSERT_TRUE(points[i].y >= 0 && points[i].y <= kSize);
    }
}

/**
 * @brief Heading 0 points up: the tip is above the tail, both on the centre line.
 */
void test_arrow_north_points_up() {
    lv_point_precise_t p[icons::kArrowPoints];
    icons::arrow_outline(0.0, kSize, p);

    TEST_ASSERT_INT32_WITHIN(1, kSize / 2, static_cast<int32_t>(p[icons::kArrowTail].x));
    TEST_ASSERT_INT32_WITHIN(1, kSize / 2, static_cast<int32_t>(p[icons::kArrowTip].x));
    TEST_ASSERT_TRUE(p[icons::kArrowTip].y < p[icons::kArrowTail].y);
}

/**
 * @brief Heading 90 points right.
 */
void test_arrow_east_points_right() {
    lv_point_precise_t p[icons::kArrowPoints];
    icons::arrow_outline(90.0, kSize, p);

    TEST_ASSERT_INT32_WITHIN(1, kSize / 2, static_cast<int32_t>(p[icons::kArrowTip].y));
    TEST_ASSERT_TRUE(p[icons::kArrowTip].x > p[icons::kArrowTail].x);
}

/**
 * @brief No heading makes the arrow leave its box.
 */
void test_arrow_stays_inside() {
    for (int deg = 0; deg < 360; deg += 15) {
        lv_point_precise_t p[icons::kArrowPoints];
        icons::arrow_outline(deg, kSize, p);
        assert_inside(p, icons::kArrowPoints);
    }
}

/**
 * @brief The plane outline stays inside its box and is a closed shape.
 */
void test_plane_outline() {
    lv_point_precise_t plane[icons::kPlanePoints];
    icons::plane_outline(kSize, plane);
    assert_inside(plane, icons::kPlanePoints);
    TEST_ASSERT_TRUE(plane[0].x == plane[icons::kPlanePoints - 1].x && plane[0].y == plane[icons::kPlanePoints - 1].y);

}

/**
 * @brief The pin is a round head over a point: inside its box, point at the bottom centre,
 *        and the sides meeting the head where they just touch it.
 */
void test_pin_shape() {
    const icons::PinShape pin = icons::pin_shape(kSize);

    TEST_ASSERT_TRUE(pin.head.x - pin.head_radius >= 0 && pin.head.x + pin.head_radius <= kSize);
    TEST_ASSERT_TRUE(pin.head.y - pin.head_radius >= 0);
    TEST_ASSERT_INT32_WITHIN(1, kSize / 2, static_cast<int32_t>(pin.tip.x));
    TEST_ASSERT_INT32_WITHIN(1, kSize, static_cast<int32_t>(pin.tip.y));
    TEST_ASSERT_TRUE(pin.head_radius * 2 > kSize * 3 / 5);  // a big head reads as a pin, not a diamond
    for (const lv_point_precise_t& side : {pin.left, pin.right}) {
        const float dx = static_cast<float>(side.x - pin.head.x);
        const float dy = static_cast<float>(side.y - pin.head.y);
        TEST_ASSERT_FLOAT_WITHIN(2.0f, static_cast<float>(pin.head_radius), std::sqrt(dx * dx + dy * dy));
    }
    TEST_ASSERT_TRUE(pin.left.x < pin.tip.x && pin.right.x > pin.tip.x);
}

/** The hole in the head is what makes it a location pin: visible, but well inside. */
void test_pin_hole() {
    const icons::PinShape pin = icons::pin_shape(17);  // the size used on the small screen

    TEST_ASSERT_TRUE(pin.hole_radius >= 2);
    TEST_ASSERT_TRUE(pin.hole_radius * 2 <= pin.head_radius);
}

/** @brief The fill's triangles cover the whole plane: their areas add up to the outline's. */
void test_plane_triangles_fill_the_outline() {
    lv_point_precise_t p[icons::kPlanePoints];
    icons::plane_outline(1000, p);
    double outline = 0.0;  // twice the area, by the shoelace formula
    for (size_t i = 0; i + 1 < icons::kPlanePoints; ++i) {
        outline += static_cast<double>(p[i].x) * p[i + 1].y - static_cast<double>(p[i + 1].x) * p[i].y;
    }
    double filled = 0.0;
    for (const auto& t : icons::kPlaneTriangles) {
        const double ax = p[t[1]].x - p[t[0]].x, ay = p[t[1]].y - p[t[0]].y;
        const double bx = p[t[2]].x - p[t[0]].x, by = p[t[2]].y - p[t[0]].y;
        filled += std::fabs(ax * by - ay * bx);
    }
    TEST_ASSERT_TRUE(std::fabs(filled - std::fabs(outline)) <= 0.01 * std::fabs(outline));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_plane_triangles_fill_the_outline);
    RUN_TEST(test_arrow_north_points_up);
    RUN_TEST(test_arrow_east_points_right);
    RUN_TEST(test_arrow_stays_inside);
    RUN_TEST(test_plane_outline);
    RUN_TEST(test_pin_shape);
    RUN_TEST(test_pin_hole);
    return UNITY_END();
}
