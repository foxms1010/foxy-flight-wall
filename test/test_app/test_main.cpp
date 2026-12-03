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

#include <algorithm>  // std::min
#include <cstdint>    // uint32_t
#include <cstring>    // strcmp, strncpy

#include "app/app.h"
#include "app/demo_flights.h"
#include "app/flight.h"
#include "app/flight_list.h"
#include "app/flight_source.h"
#include "app/opensky_parser.h"
#include "app/strings.h"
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
    app_use_flight_source(nullptr);        // back to the demo source for the next test
    app_set_observer(demo::kObserver);     // and the demo viewer position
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
 * @brief A FlightSource whose answers the test controls: it counts refresh requests and
 *        returns whatever result was queued.
 */
class ScriptedSource : public FlightSource {
public:
    int request_count = 0;  ///< Times request_refresh() was called.

    /**
     * @brief Queues the next poll() result.
     *
     * @param status        What poll() reports, once.
     * @param flights       Flights delivered when @p status is kUpdated.
     * @param flight_count  Number of entries in @p flights.
     */
    void queue(FetchStatus status, const Flight* flights = nullptr, size_t flight_count = 0) {
        next_status_ = status;
        count_ = std::min(flight_count, app_cfg::kMaxFlights);
        for (size_t i = 0; i < count_; ++i) {
            flights_[i] = flights[i];
        }
    }

    void request_refresh() override { ++request_count; }

    FetchStatus poll(Flight* out, size_t max_flights, size_t* count) override {
        const FetchStatus status = next_status_;
        next_status_ = FetchStatus::kNothingNew;  // each result is reported once
        if (status == FetchStatus::kUpdated) {
            *count = std::min(count_, max_flights);
            for (size_t i = 0; i < *count; ++i) {
                out[i] = flights_[i];
            }
        }
        return status;
    }

private:
    FetchStatus next_status_ = FetchStatus::kNothingNew;
    Flight flights_[app_cfg::kMaxFlights] = {};
    size_t count_ = 0;
};

/**
 * @brief Builds an airborne flight a given number of degrees north of the demo viewer.
 *
 * Bigger offsets are farther away, so offsets decide the closest-first order.
 *
 * @param callsign      Name to find it by on screen.
 * @param icao24        Unique ID; the app uses it to follow one aircraft across refreshes.
 * @param north_offset  Degrees of latitude north of demo::kObserver.
 * @return The flight.
 */
static Flight make_flight(const char* callsign, const char* icao24, double north_offset) {
    Flight f{};
    strncpy(f.callsign, callsign, sizeof(f.callsign) - 1);
    strncpy(f.icao24, icao24, sizeof(f.icao24) - 1);
    f.latitude_deg = demo::kObserver.lat_deg + north_offset;
    f.longitude_deg = demo::kObserver.lon_deg;
    f.baro_altitude_m = 3000.0f;
    f.velocity_mps = 200.0f;
    f.heading_deg = 90.0f;
    f.on_ground = false;
    return f;
}

/**
 * @brief Builds an airborne flight at an exact position.
 *
 * @param callsign  Name to find it by on screen.
 * @param icao24    Unique ID.
 * @param lat       Latitude, degrees.
 * @param lon       Longitude, degrees.
 * @return The flight.
 */
static Flight make_flight_at(const char* callsign, const char* icao24, double lat, double lon) {
    Flight f = make_flight(callsign, icao24, 0.0);
    f.latitude_deg = lat;
    f.longitude_deg = lon;
    return f;
}

/** True if some label on the screen shows exactly @p text. */
static bool screen_shows(const char* text) {
    return has_label_text(lv_screen_active(), text);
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
 * @brief Setup asks the source for data right away, and shows what comes back.
 */
void test_setup_requests_first_refresh() {
    ScriptedSource source;
    const Flight list[] = {make_flight("FIRST", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, list, 1);
    app_use_flight_source(&source);

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_EQUAL_INT(1, source.request_count);
    TEST_ASSERT_TRUE(screen_shows("FIRST"));
}

/**
 * @brief The source is asked again every kPollIntervalMs, and not before.
 */
void test_refresh_repeats_each_poll_interval() {
    ScriptedSource source;
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());  // fake clock is at 0

    fake_hal_set_tick_ms(app_cfg::kPollIntervalMs - 1);
    app_loop();
    TEST_ASSERT_EQUAL_INT(1, source.request_count);

    fake_hal_set_tick_ms(app_cfg::kPollIntervalMs);
    app_loop();
    TEST_ASSERT_EQUAL_INT(2, source.request_count);
}

/**
 * @brief A fresh list replaces the old one on screen.
 */
void test_update_replaces_flights() {
    ScriptedSource source;
    const Flight first[] = {make_flight("OLD1", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, first, 1);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());
    TEST_ASSERT_TRUE(screen_shows("OLD1"));

    const Flight second[] = {make_flight("NEW1", "000002", 0.01)};
    source.queue(FetchStatus::kUpdated, second, 1);
    app_loop();

    TEST_ASSERT_TRUE(screen_shows("NEW1"));
}

/**
 * @brief A refresh keeps showing the same aircraft even if it moved in the closest-first order,
 *        so the card doesn't jump every poll.
 */
void test_update_keeps_current_aircraft() {
    ScriptedSource source;
    const Flight first[] = {make_flight("AAA", "000001", 0.01), make_flight("BBB", "000002", 0.02),
                            make_flight("CCC", "000003", 0.03)};
    source.queue(FetchStatus::kUpdated, first, 3);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    fake_hal_set_tick_ms(app_cfg::kCardIntervalMs);
    app_loop();  // rotate to the second card
    TEST_ASSERT_TRUE(screen_shows("BBB"));

    // New data: BBB is now the farthest, so it moves from position 2 to 3 in the sorted list.
    const Flight second[] = {make_flight("AAA", "000001", 0.01), make_flight("BBB", "000002", 0.05),
                             make_flight("CCC", "000003", 0.005)};
    source.queue(FetchStatus::kUpdated, second, 3);
    app_loop();

    TEST_ASSERT_TRUE(screen_shows("BBB"));
}

/**
 * @brief A failed refresh keeps the list that was already showing.
 */
void test_failed_refresh_keeps_list() {
    ScriptedSource source;
    const Flight first[] = {make_flight("KEEP", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, first, 1);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    source.queue(FetchStatus::kFailed);
    app_loop();

    TEST_ASSERT_TRUE(screen_shows("KEEP"));
}

/**
 * @brief A refresh with no aircraft in the air shows the "no flights" message.
 */
void test_empty_update_shows_no_flights() {
    ScriptedSource source;
    const Flight first[] = {make_flight("GONE", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, first, 1);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    source.queue(FetchStatus::kUpdated);  // updated, but empty
    app_loop();

    TEST_ASSERT_TRUE(screen_shows(strings::kNoFlights));
}

/**
 * @brief The viewer position decides which aircraft is closest.
 *
 * Two aircraft sit 0.01 and 0.02 degrees north of a viewer at (10, 10). From there "NEAR" is
 * closest. Measured from the demo viewer in Atlanta (which is north-west of both), "FAR" would
 * be closest instead, so this fails if the app ignores app_set_observer().
 */
void test_observer_decides_closest() {
    ScriptedSource source;
    const Flight list[] = {make_flight_at("FAR", "000002", 10.02, 10.0), make_flight_at("NEAR", "000001", 10.01, 10.0)};
    source.queue(FetchStatus::kUpdated, list, 2);
    app_use_flight_source(&source);
    app_set_observer(GeoPoint{10.0, 10.0});

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_TRUE(screen_shows("NEAR"));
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
    RUN_TEST(test_setup_requests_first_refresh);
    RUN_TEST(test_refresh_repeats_each_poll_interval);
    RUN_TEST(test_update_replaces_flights);
    RUN_TEST(test_update_keeps_current_aircraft);
    RUN_TEST(test_failed_refresh_keeps_list);
    RUN_TEST(test_empty_update_shows_no_flights);
    RUN_TEST(test_observer_decides_closest);
    return UNITY_END();
}
