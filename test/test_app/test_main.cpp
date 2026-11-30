// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for app_setup() and app_loop(), run against the fake HAL.
 *
 * These check the startup sequence and the main loop from the outside: what's on screen after
 * setup, how a HAL failure is passed up, and that the loop rotates flight cards on the HAL clock
 * and on a tap through the HAL pointer.
 */
#include <lvgl.h>
#include <unity.h>

#include <cstdint>  // uint32_t
#include <cstring>  // strcmp

#include "app/app.h"
#include "app/demo_flights.h"
#include "app/flight.h"
#include "app/flight_list.h"
#include "app/opensky_parser.h"
#include "platform/fake/hal_fake.h"
#include "platform/fake/platform_config.h"

/**
 * Loop passes per step of a simulated tap. LVGL reads input and redraws every
 * LV_DEF_REFR_PERIOD ms, so this covers three of those periods of fake time: enough for
 * LVGL to see each pointer change, whatever kLoopSleepMs is set to.
 */
constexpr int kLoopsPerPhase = static_cast<int>((3 * LV_DEF_REFR_PERIOD) / app_cfg::kLoopSleepMs + 1);

/** The demo flights as the app should order them, computed independently by setUp(). */
static Flight g_expected[app_cfg::kMaxFlights];
static size_t g_expected_count = 0;

/**
 * @brief Runs before every test: resets the fake HAL and works out the expected flight order.
 *
 * Does not call lv_init(), because app_setup() owns that. The expected order comes from the
 * parser and list modules, which have their own tests; here we check the app wires them up.
 */
void setUp() {
    fake_hal_reset();
    const size_t parsed = parse_opensky_states(demo::kOpenSkyStatesJson, strlen(demo::kOpenSkyStatesJson),
                                               g_expected, app_cfg::kMaxFlights);
    g_expected_count = select_airborne_by_distance(g_expected, parsed, demo::kObserver);
}

/**
 * @brief Runs after every test: shuts LVGL down (a no-op if it never started) and resets the fake.
 */
void tearDown() {
    lv_deinit();
    fake_hal_reset();
}

/**
 * @brief Runs app_loop() a number of times. Each pass advances the fake clock by one sleep.
 *
 * @param count  Number of loop passes.
 */
static void run_loops(int count) {
    for (int i = 0; i < count; ++i) {
        app_loop();
    }
}

/**
 * @brief Searches @p obj and everything inside it for a label showing exactly @p text.
 *
 * @param obj   Object to start from, usually the active screen.
 * @param text  Text to look for.
 * @return True if some label shows that text.
 */
static bool has_label_text(lv_obj_t* obj, const char* text) {
    if (lv_obj_check_type(obj, &lv_label_class) && strcmp(lv_label_get_text(obj), text) == 0) {
        return true;
    }
    const uint32_t count = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < count; ++i) {
        if (has_label_text(lv_obj_get_child(obj, static_cast<int32_t>(i)), text)) {
            return true;
        }
    }
    return false;
}

/**
 * @brief True if the screen is showing the card for the expected flight at @p index.
 *
 * @param index  Position in the expected closest-first list.
 * @return Whether that flight's callsign is on screen.
 */
static bool showing_flight(size_t index) {
    return has_label_text(lv_screen_active(), g_expected[index].callsign);
}

/**
 * @brief The demo data has enough airborne flights for these tests to mean something.
 */
void test_demo_data_has_flights() {
    TEST_ASSERT_TRUE(g_expected_count >= 2);
}

/**
 * @brief Successful setup returns true and shows the closest airborne flight.
 */
void test_setup_shows_closest_flight() {
    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_NOT_NULL(lv_display_get_default());
    TEST_ASSERT_TRUE(showing_flight(0));
}

/**
 * @brief Setup initializes the display and input exactly once, as hal.h requires.
 */
void test_setup_initializes_hal_once() {
    app_setup();

    TEST_ASSERT_EQUAL_INT(1, fake_hal_init_call_count());
}

/**
 * @brief If the HAL fails, setup returns false and builds nothing.
 */
void test_setup_returns_false_when_hal_fails() {
    fake_hal_set_init_fails(true);

    TEST_ASSERT_FALSE(app_setup());

    TEST_ASSERT_NULL(lv_display_get_default());
}

/**
 * @brief Setup makes LVGL read time from the HAL clock.
 */
void test_setup_registers_hal_tick() {
    TEST_ASSERT_TRUE(app_setup());

    fake_hal_set_tick_ms(5000);

    TEST_ASSERT_EQUAL_UINT32(5000, lv_tick_get());
}

/**
 * @brief Each loop pass sleeps for the configured period, through the HAL.
 */
void test_loop_sleeps_for_loop_period() {
    TEST_ASSERT_TRUE(app_setup());

    app_loop();

    TEST_ASSERT_EQUAL_UINT64(app_cfg::kLoopSleepMs, fake_hal_total_slept_ms());
}

/**
 * @brief The card stays put until kCardIntervalMs has passed, then shows the next flight.
 */
void test_card_rotates_after_interval() {
    TEST_ASSERT_TRUE(app_setup());  // fake clock is at 0

    fake_hal_set_tick_ms(app_cfg::kCardIntervalMs - 1);
    app_loop();
    TEST_ASSERT_TRUE(showing_flight(0));

    fake_hal_set_tick_ms(app_cfg::kCardIntervalMs);
    app_loop();
    TEST_ASSERT_TRUE(showing_flight(1));
}

/**
 * @brief End to end: a tap anywhere on the card shows the next flight without waiting.
 *
 * Exercises the whole path a real tap takes: HAL pointer, LVGL's input timer (driven by the
 * HAL clock through app_loop()), the click event and the app's handler.
 */
void test_tap_shows_next_flight() {
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);  // first render
    TEST_ASSERT_TRUE(showing_flight(0));

    const int32_t x = platform_cfg::kDisplayWidth / 2;  // middle of the screen
    const int32_t y = platform_cfg::kDisplayHeight / 2;
    fake_hal_set_pointer(x, y, true);   // finger down
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer(x, y, false);  // finger up: LVGL sends LV_EVENT_CLICKED
    run_loops(kLoopsPerPhase);

    TEST_ASSERT_TRUE(showing_flight(1));
}

/**
 * @brief Test runner entry point. Each RUN_TEST call is wrapped in setUp() and tearDown().
 *
 * @return The number of failed tests (0 means every test passed).
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_demo_data_has_flights);
    RUN_TEST(test_setup_shows_closest_flight);
    RUN_TEST(test_setup_initializes_hal_once);
    RUN_TEST(test_setup_returns_false_when_hal_fails);
    RUN_TEST(test_setup_registers_hal_tick);
    RUN_TEST(test_loop_sleeps_for_loop_period);
    RUN_TEST(test_card_rotates_after_interval);
    RUN_TEST(test_tap_shows_next_flight);
    return UNITY_END();
}
