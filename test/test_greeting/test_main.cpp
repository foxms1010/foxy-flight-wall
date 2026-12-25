// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the Christmas greeting screen.
 */
#include <lvgl.h>
#include <unity.h>

#include <cmath>    // std::cos
#include <cstring>  // strcmp

#include "app/greeting.h"
#include "app/hal.h"
#include "app/script_fonts.h"
#include "app/strings.h"
#include "platform/fake/hal_fake.h"

/** @brief Starts LVGL with the fake display. */
void setUp() {
    fake_hal_reset();
    lv_init();
    hal_init_display_and_input();
}

/** @brief Shuts LVGL down. */
void tearDown() {
    lv_deinit();
    fake_hal_reset();
}

/** @return Whether a label directly on @p screen shows @p text. */
static bool shows(lv_obj_t* screen, const char* text) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t* child = lv_obj_get_child(screen, static_cast<int32_t>(i));
        if (lv_obj_check_type(child, &lv_label_class) && strcmp(lv_label_get_text(child), text) == 0) {
            return true;
        }
    }
    return false;
}

/** @brief The message, who it is from and the date are all there. */
void test_shows_the_message_and_date() {
    const GreetingHandles g = greeting_create();
    TEST_ASSERT_TRUE(shows(g.screen, strings::kGreetingTitle));
    TEST_ASSERT_TRUE(shows(g.screen, strings::kGreetingFrom));
    TEST_ASSERT_TRUE(shows(g.screen, strings::kGreetingDate));
}

/** @brief A board can supply its own wording, so names needn't be in the repository. */
void test_shows_given_wording() {
    const GreetingHandles g = greeting_create(GreetingText{"Hello, Sam!", "Love,\nus"});
    TEST_ASSERT_TRUE(shows(g.screen, "Hello, Sam!"));
    TEST_ASSERT_TRUE(shows(g.screen, "Love,\nus"));
    TEST_ASSERT_TRUE(shows(g.screen, strings::kGreetingDate));
}

/** @brief Snow falls and the plane moves as time passes. */
void test_snow_and_plane_move() {
    const GreetingHandles g = greeting_create();
    greeting_animate(g, 1000);
    lv_obj_update_layout(g.screen);
    const int32_t flake_y = lv_obj_get_y(g.flakes[0]);
    const int32_t plane_x = lv_obj_get_x(g.plane);
    greeting_animate(g, 1500);
    lv_obj_update_layout(g.screen);
    TEST_ASSERT_NOT_EQUAL(flake_y, lv_obj_get_y(g.flakes[0]));
    TEST_ASSERT_GREATER_THAN(plane_x, lv_obj_get_x(g.plane));
}

/** @brief One lap: up the front from bottom left to top right, then back behind. */
void test_orbit_runs_in_front_then_behind() {
    constexpr uint32_t kLap = greeting_cfg::kOrbitMs;
    const OrbitPoint start = greeting_orbit(0, 800, 480);
    const OrbitPoint front = greeting_orbit(kLap / 4, 800, 480);
    const OrbitPoint turn = greeting_orbit(kLap / 2, 800, 480);
    const OrbitPoint back = greeting_orbit(3 * kLap / 4, 800, 480);

    TEST_ASSERT_TRUE(start.x < 200 && turn.x > 600);  // left end, right end
    TEST_ASSERT_TRUE(start.y > turn.y);                // bottom left to top right
    TEST_ASSERT_TRUE(front.in_front);
    TEST_ASSERT_FALSE(back.in_front);
    TEST_ASSERT_TRUE(front.y > back.y);                // the near side is the lower one
    TEST_ASSERT_TRUE(front.scale > 1.0f && back.scale < 1.0f);
    TEST_ASSERT_TRUE(std::cos(front.heading_rad) > 0.0f && std::cos(back.heading_rad) < 0.0f);
}

/** @brief The plane shrinks sharply as it turns at the top right, so the path reads as depth. */
void test_plane_shrinks_at_the_far_turn() {
    constexpr uint32_t kLap = greeting_cfg::kOrbitMs;
    const float near = greeting_orbit(kLap / 4, 800, 480).scale;
    const float turn = greeting_orbit(kLap / 2, 800, 480).scale;
    const float far = greeting_orbit(3 * kLap / 4, 800, 480).scale;
    TEST_ASSERT_TRUE(turn < 0.5f * near);
    TEST_ASSERT_TRUE(far < 0.35f * near);
}

/** @brief The plane is drawn over the tree on the near side and under it on the far side. */
void test_plane_passes_in_front_and_behind_the_tree() {
    const GreetingHandles g = greeting_create();
    greeting_animate(g, greeting_cfg::kOrbitMs / 4);
    TEST_ASSERT_GREATER_THAN(lv_obj_get_index(g.tree), lv_obj_get_index(g.plane));
    TEST_ASSERT_GREATER_THAN(lv_obj_get_index(g.lights[greeting_cfg::kLights - 1]), lv_obj_get_index(g.plane));
    greeting_animate(g, 3 * greeting_cfg::kOrbitMs / 4);
    TEST_ASSERT_LESS_THAN(lv_obj_get_index(g.tree), lv_obj_get_index(g.plane));
}

/** @brief Every label is in the script font, which has every letter it needs. */
void test_text_is_in_script() {
    const GreetingHandles g = greeting_create();
    int labels = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(g.screen); ++i) {
        lv_obj_t* child = lv_obj_get_child(g.screen, static_cast<int32_t>(i));
        if (!lv_obj_check_type(child, &lv_label_class)) {
            continue;
        }
        ++labels;
        const lv_font_t* font = lv_obj_get_style_text_font(child, LV_PART_MAIN);
        TEST_ASSERT_EQUAL_PTR(lv_font_get_bitmap_fmt_txt, font->get_glyph_bitmap);
        TEST_ASSERT_TRUE(font == &font_script_16 || font == &font_script_17 || font == &font_script_27 ||
                         font == &font_script_32 || font == &font_script_37 || font == &font_script_67);
        for (const char* c = lv_label_get_text(child); *c != '\0'; ++c) {
            lv_font_glyph_dsc_t glyph;
            TEST_ASSERT_TRUE(*c == '\n' || lv_font_get_glyph_dsc(font, &glyph, static_cast<uint32_t>(*c), 0));
        }
    }
    TEST_ASSERT_EQUAL_INT(3, labels);
}

/** @brief The lights change colour every blink. */
void test_lights_blink() {
    const GreetingHandles g = greeting_create();
    greeting_animate(g, 0);
    const lv_color_t first = lv_obj_get_style_bg_color(g.lights[0], LV_PART_MAIN);
    greeting_animate(g, greeting_cfg::kBlinkMs);
    TEST_ASSERT_FALSE(lv_color_eq(first, lv_obj_get_style_bg_color(g.lights[0], LV_PART_MAIN)));
}

/** @brief It stays long enough to read, waits for an answer, but not for ever. */
void test_when_it_is_done() {
    TEST_ASSERT_FALSE(greeting_done(greeting_cfg::kMinShowMs - 1, true));
    TEST_ASSERT_TRUE(greeting_done(greeting_cfg::kMinShowMs, true));
    TEST_ASSERT_FALSE(greeting_done(greeting_cfg::kMinShowMs, false));
    TEST_ASSERT_TRUE(greeting_done(greeting_cfg::kMaxShowMs, false));
}

/** @brief Runs the greeting tests. */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_shows_the_message_and_date);
    RUN_TEST(test_shows_given_wording);
    RUN_TEST(test_snow_and_plane_move);
    RUN_TEST(test_lights_blink);
    RUN_TEST(test_orbit_runs_in_front_then_behind);
    RUN_TEST(test_plane_shrinks_at_the_far_turn);
    RUN_TEST(test_plane_passes_in_front_and_behind_the_tree);
    RUN_TEST(test_text_is_in_script);
    RUN_TEST(test_when_it_is_done);
    return UNITY_END();
}
