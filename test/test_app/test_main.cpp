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
#include <cstdio>     // snprintf
#include <cstring>    // strcmp, strncpy

#include "app/address_book.h"
#include "app/settings.h"
#include "platform/fake/fake_settings_store.h"
#include "app/app.h"
#include "app/demo_flights.h"
#include "app/flight.h"
#include "app/flight_list.h"
#include "app/flight_source.h"
#include "app/greeting.h"
#include "app/opensky_parser.h"
#include "app/strings.h"
#include "platform/fake/fake_updater.h"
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
    app_show_greeting(false);
    app_set_home_label(strings::kSantaHome);
    app_use_settings(nullptr, nullptr, nullptr);  // and no saved entries or storage
    app_set_observer(demo::kObserver);     // and the demo viewer position
    app_set_location_name(strings::kDemoLocationName);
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

/** First label under @p obj showing exactly @p text, or nullptr. */
static lv_obj_t* find_label(lv_obj_t* obj, const char* text) {
    if (lv_obj_check_type(obj, &lv_label_class) && strcmp(lv_label_get_text(obj), text) == 0) {
        return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* found = find_label(lv_obj_get_child(obj, static_cast<int32_t>(i)), text);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

/** First label under @p obj whose text starts with @p start, or nullptr. */
static lv_obj_t* find_label_prefix(lv_obj_t* obj, const char* start) {
    if (lv_obj_check_type(obj, &lv_label_class) && strncmp(lv_label_get_text(obj), start, strlen(start)) == 0) {
        return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* found = find_label_prefix(lv_obj_get_child(obj, static_cast<int32_t>(i)), start);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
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

    SearchSettings area{};  ///< Latest configure() argument.
    int configure_count = 0;
    int connected = -1;  ///< What connected_network() reports.
    LinkState link = LinkState::kUp;  ///< What link_state() reports.
    LinkState link_state() const override { return link; }

    size_t network_count = 0;           ///< From set_networks().
    char first_password[book_cfg::kPasswordSize] = "";

    void set_networks(const NetworkEntry* networks, size_t count) override {
        network_count = count;
        strncpy(first_password, count > 0 ? networks[0].password : "", sizeof(first_password) - 1);
    }

    void configure(const SearchSettings& settings) override {
        area = settings;
        ++configure_count;
    }

    int connected_network() const override { return connected; }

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

/** Before the network is up, the empty card says it is connecting, not that the sky is empty. */
void test_card_says_connecting() {
    ScriptedSource source;
    source.link = LinkState::kConnecting;
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_TRUE(screen_shows(strings::kConnecting));
    TEST_ASSERT_FALSE(screen_shows(strings::kNoFlights));
}

/** Connected but no answer yet, then an empty answer. */
void test_card_waits_for_first_answer() {
    ScriptedSource source;
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());
    TEST_ASSERT_TRUE(screen_shows(strings::kLooking));

    source.queue(FetchStatus::kUpdated);
    app_loop();

    TEST_ASSERT_TRUE(screen_shows(strings::kNoFlights));
}

/** The card follows the link as it changes, without waiting for a fetch. */
void test_card_says_no_wifi() {
    ScriptedSource source;
    source.link = LinkState::kConnecting;
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    source.link = LinkState::kDown;
    app_loop();

    TEST_ASSERT_TRUE(screen_shows(strings::kNoWifi));
}

/** Wi-Fi works but the flight service doesn't: don't blame the network. */
void test_card_says_no_flight_data() {
    ScriptedSource source;
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    source.queue(FetchStatus::kFailed);
    app_loop();

    TEST_ASSERT_TRUE(screen_shows(strings::kNoData));
}

/** Old flights stay up when something breaks, with a warning that goes away again. */
void test_stale_flights_are_marked() {
    ScriptedSource source;
    const Flight first[] = {make_flight("KEEP", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, first, 1);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    source.link = LinkState::kDown;
    app_loop();
    TEST_ASSERT_TRUE(screen_shows("KEEP"));
    TEST_ASSERT_TRUE(screen_shows(strings::kOffline));

    source.link = LinkState::kUp;
    source.queue(FetchStatus::kFailed);
    app_loop();
    TEST_ASSERT_TRUE(screen_shows(strings::kNotUpdating));

    source.queue(FetchStatus::kUpdated, first, 1);
    app_loop();
    TEST_ASSERT_FALSE(screen_shows(strings::kNotUpdating));
    TEST_ASSERT_TRUE(screen_shows(strings::kTapForNext));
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
 * @brief Finds the gear button: the only clickable thing inside the card.
 *
 * @param obj  Object to search inside.
 * @return The first clickable descendant, or nullptr.
 */
static lv_obj_t* find_clickable_child(lv_obj_t* obj) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* child = lv_obj_get_child(obj, static_cast<int32_t>(i));
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE)) {
            return child;
        }
        lv_obj_t* found = find_clickable_child(child);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

/**
 * @brief A tap on the gear opens the settings screens.
 */
void test_tap_on_gear_opens_settings() {
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    lv_obj_t* card = lv_obj_get_child(lv_screen_active(), 0);
    lv_obj_t* gear = find_clickable_child(card);
    TEST_ASSERT_NOT_NULL(gear);
    lv_area_t area;
    lv_obj_get_coords(gear, &area);
    const int32_t x = (area.x1 + area.x2) / 2;
    const int32_t y = (area.y1 + area.y2) / 2;

    fake_hal_set_pointer(x, y, true);
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer(x, y, false);
    run_loops(kLoopsPerPhase);

    TEST_ASSERT_TRUE(screen_shows(strings::kSettings));
}

/**
 * @brief Without a name from the platform, the card names the demo location.
 */
void test_shows_demo_location_by_default() {
    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_TRUE(screen_shows(strings::kDemoLocationName));
}

/**
 * @brief The platform's location name is shown on the card.
 */
void test_shows_location_name() {
    app_set_location_name("Test House");

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_TRUE(screen_shows("Test House"));
}

/**
 * @brief The badge's direction points from the viewer to the aircraft: an aircraft due
 *        north of the viewer is "km N", even though it is flying east.
 */
void test_direction_is_from_viewer_to_aircraft() {
    ScriptedSource source;
    const Flight list[] = {make_flight("NORTH", "000001", 0.05)};
    source.queue(FetchStatus::kUpdated, list, 1);
    app_use_flight_source(&source);

    TEST_ASSERT_TRUE(app_setup());

    char expected[16];
    snprintf(expected, sizeof(expected), strings::kDistanceUnitMilesFmt, strings::kCompassPoints[0]);  // miles by default
    TEST_ASSERT_TRUE(screen_shows(expected));
}

/** Two places and two networks, as a platform might preload them. */
static const AddressBook* test_book() {
    static AddressBook book;
    UserPrefs unused = prefs_defaults();
    book = book_empty();
    const LocationEntry locations[] = {{"Home", 10.0, 10.0}, {"Office", 20.0, 20.0}};
    const NetworkEntry networks[] = {{"HomeNet", "password1", "Home"}, {"WorkNet", "password2", "Office"}};
    for (const LocationEntry& e : locations) {
        book_put_location(book, -1, e, unused);
    }
    for (const NetworkEntry& e : networks) {
        book_put_network(book, -1, e, unused);
    }
    return &book;
}

static lv_obj_t* find_clickable_child(lv_obj_t* obj);

/** Clicks the button holding the label @p text on the active screen, then runs the loop. */
static void click(const char* text) {
    lv_obj_t* obj = find_label(lv_screen_active(), text);
    TEST_ASSERT_NOT_NULL_MESSAGE(obj, text);
    while (obj != nullptr && !lv_obj_check_type(obj, &lv_button_class) && !lv_obj_has_flag(obj, LV_OBJ_FLAG_CLICKABLE)) {
        obj = lv_obj_get_parent(obj);
    }
    TEST_ASSERT_NOT_NULL(obj);
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    app_loop();
}

/** Opens settings from the card. */
static void open_settings() {
    lv_obj_t* gear = find_clickable_child(lv_obj_get_child(lv_screen_active(), 0));
    TEST_ASSERT_NOT_NULL(gear);
    lv_obj_send_event(gear, LV_EVENT_CLICKED, nullptr);
    app_loop();
}

/** The source is told where to search, from saved lists and settings, before the first request. */
void test_source_is_configured_at_setup() {
    ScriptedSource source;
    app_use_flight_source(&source);
    app_use_settings(nullptr, nullptr, test_book());

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_EQUAL_INT(1, source.configure_count);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, static_cast<float>(source.area.observer.lat_deg));
    TEST_ASSERT_EQUAL_FLOAT(48.0f, static_cast<float>(source.area.radius_km));  // 30 miles
    TEST_ASSERT_EQUAL_INT(-1, source.area.network);
    TEST_ASSERT_TRUE(screen_shows("Home"));
}

/** Picking a location takes effect on closing settings, and is saved. */
void test_new_location_applies_on_close_and_is_saved() {
    ScriptedSource source;
    FakeSettingsStore store;
    app_use_flight_source(&source);
    app_use_settings(&store, nullptr, test_book());
    TEST_ASSERT_TRUE(app_setup());

    open_settings();
    click(strings::kLocation);
    click("Office");
    TEST_ASSERT_EQUAL_INT(1, source.configure_count);  // not yet
    click(LV_SYMBOL_LEFT);
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_EQUAL_INT(2, source.configure_count);
    TEST_ASSERT_EQUAL_FLOAT(20.0f, static_cast<float>(source.area.observer.lat_deg));
    TEST_ASSERT_EQUAL_INT(2, source.request_count);
    TEST_ASSERT_TRUE(screen_shows("Office"));
    TEST_ASSERT_EQUAL_STRING("Office", prefs_load(store).location);
}

/** Closing settings without a change keeps the flights and asks for nothing. */
void test_close_without_change_keeps_flights() {
    ScriptedSource source;
    const Flight list[] = {make_flight("STAY", "000001", 0.01)};
    source.queue(FetchStatus::kUpdated, list, 1);
    app_use_flight_source(&source);
    TEST_ASSERT_TRUE(app_setup());

    open_settings();
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_TRUE(screen_shows("STAY"));
    TEST_ASSERT_EQUAL_INT(1, source.request_count);
}

/** With Match Wi-Fi, joining another network moves the location. */
void test_connected_network_moves_location() {
    ScriptedSource source;
    app_use_flight_source(&source);
    app_use_settings(nullptr, nullptr, test_book());
    TEST_ASSERT_TRUE(app_setup());

    source.connected = 1;
    app_loop();

    TEST_ASSERT_EQUAL_FLOAT(20.0f, static_cast<float>(source.area.observer.lat_deg));
    TEST_ASSERT_TRUE(screen_shows("Office"));
}

/** Saved card time, brightness and units are used from the start. */
void test_saved_settings_are_used() {
    FakeSettingsStore store;
    UserPrefs prefs = prefs_defaults();
    prefs.card_seconds = 10;
    prefs.brightness_pct = 60;
    prefs.miles = true;
    prefs_save(store, prefs);
    app_use_settings(&store, nullptr, nullptr);

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_EQUAL_INT(60, fake_hal_brightness_pct());
    fake_hal_set_tick_ms(9999);
    app_loop();
    TEST_ASSERT_TRUE(showing_flight(0));
    fake_hal_set_tick_ms(10000);
    app_loop();
    TEST_ASSERT_TRUE(showing_flight(1));
    char unit[16];
    snprintf(unit, sizeof(unit), "%s", "mi ");
    TEST_ASSERT_NOT_NULL(find_label_prefix(lv_screen_active(), unit));
}

/** The source is given the saved networks, with passwords, to join. */
void test_source_gets_networks() {
    ScriptedSource source;
    app_use_flight_source(&source);
    app_use_settings(nullptr, nullptr, test_book());

    TEST_ASSERT_TRUE(app_setup());

    TEST_ASSERT_EQUAL_size_t(2, source.network_count);
    TEST_ASSERT_EQUAL_STRING("password1", source.first_password);
}

/** An entry changed on screen is saved, passed on, and used instead of the preloaded one. */
void test_edits_are_saved_and_win() {
    ScriptedSource source;
    FakeSettingsStore book_store;
    app_use_flight_source(&source);
    app_use_settings(nullptr, &book_store, test_book());
    TEST_ASSERT_TRUE(app_setup());

    open_settings();
    click(strings::kWifi);
    lv_obj_t* row = lv_obj_get_parent(lv_obj_get_parent(find_label(lv_screen_active(), "WorkNet")));
    lv_obj_send_event(lv_obj_get_parent(find_label(row, LV_SYMBOL_EDIT)), LV_EVENT_CLICKED, nullptr);
    app_loop();
    click(strings::kDelete);
    click(strings::kDeleteAgain);
    click(LV_SYMBOL_LEFT);
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_EQUAL_size_t(1, source.network_count);
    AddressBook saved = book_empty();
    TEST_ASSERT_TRUE(book_load(book_store, &saved));
    TEST_ASSERT_EQUAL_UINT8(1, saved.network_count);

    lv_deinit();
    ScriptedSource again;
    app_use_flight_source(&again);
    TEST_ASSERT_TRUE(app_setup());
    TEST_ASSERT_EQUAL_size_t(1, again.network_count);
}

/** After restoring, the preloaded entries are used again, including later changes to them. */
void test_restore_forgets_saved_lists() {
    static AddressBook seed;
    seed = *test_book();
    UserPrefs unused = prefs_defaults();
    AddressBook edited = seed;
    book_remove_network(edited, 0, unused);
    FakeSettingsStore book_store;
    book_save(book_store, edited);
    ScriptedSource source;
    app_use_flight_source(&source);
    app_use_settings(nullptr, &book_store, &seed);
    TEST_ASSERT_TRUE(app_setup());
    TEST_ASSERT_EQUAL_size_t(1, source.network_count);

    open_settings();
    click(strings::kRestore);
    click(strings::kRestoreAgain);
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_EQUAL_size_t(2, source.network_count);
    AddressBook saved = book_empty();
    TEST_ASSERT_FALSE(book_load(book_store, &saved));
}

/** @brief Start-up shows the greeting until the minimum time has passed and flights are in. */
void test_greeting_then_flights() {
    app_show_greeting(true);
    TEST_ASSERT_TRUE(app_setup());  // the demo source answers at once
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(has_label_text(lv_screen_active(), strings::kGreetingTitle));

    fake_hal_set_tick_ms(greeting_cfg::kMinShowMs + 1000);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(showing_flight(0));
}

/** @brief The platform's own wording reaches the screen. */
void test_greeting_uses_given_wording() {
    app_show_greeting(true, GreetingText{"Hello, Sam!", "Love,\nus"});
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(has_label_text(lv_screen_active(), "Hello, Sam!"));
}

/** @brief With no answer yet, the greeting stays up past the minimum time. */
void test_greeting_waits_for_an_answer() {
    ScriptedSource source;
    app_use_flight_source(&source);
    app_show_greeting(true);
    TEST_ASSERT_TRUE(app_setup());
    fake_hal_set_tick_ms(greeting_cfg::kMinShowMs + 1000);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(has_label_text(lv_screen_active(), strings::kGreetingTitle));

    source.queue(FetchStatus::kFailed);  // a bad answer still moves on, so the problem shows
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_FALSE(has_label_text(lv_screen_active(), strings::kGreetingTitle));
}

/** @brief A tap skips the greeting. */
void test_tap_skips_greeting() {
    app_show_greeting(true);
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer(platform_cfg::kDisplayWidth / 2, platform_cfg::kDisplayHeight / 2, true);
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer(platform_cfg::kDisplayWidth / 2, platform_cfg::kDisplayHeight / 2, false);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(showing_flight(0));
}

/** @brief The moon button: the second clickable thing in the card's bottom row. */
static lv_obj_t* find_moon(lv_obj_t* screen) {
    lv_obj_t* card = lv_obj_get_child(screen, 0);
    for (uint32_t i = 0; i < lv_obj_get_child_count(card); ++i) {
        lv_obj_t* row = lv_obj_get_child(card, static_cast<int32_t>(i));
        int seen = 0;
        for (uint32_t j = 0; j < lv_obj_get_child_count(row); ++j) {
            lv_obj_t* item = lv_obj_get_child(row, static_cast<int32_t>(j));
            if (lv_obj_has_flag(item, LV_OBJ_FLAG_USER_1) && ++seen == 1) {
                return item;
            }
        }
    }
    return nullptr;
}

/** @brief Taps the middle of @p obj the way a finger would. */
static void tap_object(lv_obj_t* obj) {
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    fake_hal_set_pointer((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2, true);
    run_loops(kLoopsPerPhase);
    fake_hal_set_pointer((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2, false);
    run_loops(kLoopsPerPhase);
}

/** @brief Santa is never the first card, and turns up exactly once further round. */
void test_santa_on_christmas_eve() {
    fake_hal_set_utc(1798131600u);
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(showing_flight(0));
    int santa_seen = 0;
    for (size_t tap = 0; tap < g_expected_count; ++tap) {  // the rest of the first lap
        lv_obj_t* card = lv_obj_get_child(lv_screen_active(), 0);
        lv_obj_send_event(card, LV_EVENT_CLICKED, nullptr);
        run_loops(kLoopsPerPhase);
        santa_seen += has_label_text(lv_screen_active(), strings::kSantaCallsign) ? 1 : 0;
    }
    TEST_ASSERT_EQUAL_INT(1, santa_seen);
}

/** @brief The moon turns the screen off; a tap only wakes it. */
void test_moon_sleeps_and_tap_wakes() {
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    lv_obj_t* card_screen = lv_screen_active();
    tap_object(find_moon(card_screen));
    TEST_ASSERT_EQUAL_INT(0, fake_hal_brightness_pct());
    TEST_ASSERT_TRUE(lv_screen_active() != card_screen);
    tap_object(lv_screen_active());
    TEST_ASSERT_TRUE(fake_hal_brightness_pct() > 0);
    TEST_ASSERT_TRUE(lv_screen_active() == card_screen);
    TEST_ASSERT_TRUE(showing_flight(0));
}

/** @brief In quiet hours the screen goes off after a minute untouched, and back on in the morning. */
void test_quiet_hours_turn_screen_off() {
    FakeSettingsStore store;
    UserPrefs prefs = prefs_defaults();
    prefs.screen_off_minute = 22 * 60;
    prefs.screen_on_minute = 7 * 60;
    prefs_save(store, prefs);
    app_use_settings(&store, nullptr, nullptr);
    fake_hal_set_utc(1783227600u);  // 2026-07-05 05:00 UTC, 1 am Eastern
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(fake_hal_brightness_pct() > 0);
    fake_hal_set_tick_ms(app_cfg::kQuietAwakeMs + 1000);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_EQUAL_INT(0, fake_hal_brightness_pct());
    fake_hal_set_utc(1783252800u);  // 8 am
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_TRUE(fake_hal_brightness_pct() > 0);
}

/** @brief An off time chosen on screen, after the greeting, takes effect once back on the card. */
void test_off_time_set_in_settings_works() {
    fake_hal_set_utc(1783227600u);  // 1 am Eastern
    app_show_greeting(true);
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    fake_hal_set_tick_ms(30000);  // past the greeting's minimum
    run_loops(kLoopsPerPhase);
    lv_obj_t* card = lv_obj_get_child(lv_screen_active(), 0);
    lv_obj_send_event(find_clickable_child(card), LV_EVENT_CLICKED, nullptr);
    run_loops(kLoopsPerPhase);
    const auto tap_row = [](const char* text) {
        lv_obj_t* label = find_label(lv_screen_active(), text);
        TEST_ASSERT_NOT_NULL_MESSAGE(label, text);
        lv_obj_send_event(lv_obj_get_parent(label), LV_EVENT_CLICKED, nullptr);
        run_loops(kLoopsPerPhase);
    };
    tap_row(strings::kDisplay);
    tap_row(strings::kScreenOffAt);
    lv_obj_t* hour = lv_obj_get_parent(find_label(lv_screen_active(), strings::kHour));
    lv_obj_send_event(lv_obj_get_parent(find_label(hour, strings::kPlus)), LV_EVENT_SHORT_CLICKED, nullptr);  // 10 pm
    for (int back = 0; back < 3; ++back) {
        tap_row(LV_SYMBOL_LEFT);  // time page, Display, menu, card
    }
    fake_hal_set_utc(1783303200u);  // 10 pm Eastern
    fake_hal_set_tick_ms(30000 + app_cfg::kQuietAwakeMs + 1000);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_EQUAL_INT(0, fake_hal_brightness_pct());
}

/** @brief Quiet hours can be chosen with everything else on screen, as in the simulator. */
void test_changing_quiet_hours_in_settings() {
    fake_hal_set_utc(1798131600u);  // Christmas Eve: the most widgets the card screen ever has
    TEST_ASSERT_TRUE(app_setup());
    run_loops(kLoopsPerPhase);
    lv_obj_send_event(find_clickable_child(lv_obj_get_child(lv_screen_active(), 0)), LV_EVENT_CLICKED, nullptr);
    run_loops(kLoopsPerPhase);
    lv_obj_t* row = lv_obj_get_parent(find_label(lv_screen_active(), strings::kDisplay));
    lv_obj_send_event(row, LV_EVENT_CLICKED, nullptr);
    run_loops(kLoopsPerPhase);
    row = lv_obj_get_parent(find_label(lv_screen_active(), strings::kScreenOffAt));
    lv_obj_send_event(row, LV_EVENT_CLICKED, nullptr);
    run_loops(kLoopsPerPhase);
    for (int press = 0; press < 8; ++press) {
        lv_obj_t* title = find_label(lv_screen_active(), strings::kMinute);
        TEST_ASSERT_NOT_NULL(title);
        lv_obj_t* plus = lv_obj_get_parent(find_label(lv_obj_get_parent(title), strings::kPlus));
        lv_obj_send_event(plus, LV_EVENT_SHORT_CLICKED, nullptr);
        run_loops(kLoopsPerPhase);
    }
}

/** @brief No flights are fetched while the Update screen is open, leaving the board to the upload. */
void test_no_fetching_while_updating() {
    ScriptedSource source;
    FakeUpdater updater;
    app_use_flight_source(&source);
    app_use_firmware_updater(&updater);
    TEST_ASSERT_TRUE(app_setup());
    lv_obj_send_event(find_clickable_child(lv_obj_get_child(lv_screen_active(), 0)), LV_EVENT_CLICKED, nullptr);
    run_loops(kLoopsPerPhase);
    lv_obj_send_event(lv_obj_get_parent(find_label(lv_screen_active(), strings::kUpdate)), LV_EVENT_CLICKED, nullptr);
    const int before = source.request_count;
    fake_hal_set_tick_ms(app_cfg::kPollIntervalMs * 3);
    run_loops(kLoopsPerPhase);
    TEST_ASSERT_EQUAL_INT(before, source.request_count);
    app_use_firmware_updater(nullptr);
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
    RUN_TEST(test_card_says_connecting);
    RUN_TEST(test_card_waits_for_first_answer);
    RUN_TEST(test_card_says_no_wifi);
    RUN_TEST(test_card_says_no_flight_data);
    RUN_TEST(test_stale_flights_are_marked);
    RUN_TEST(test_observer_decides_closest);
    RUN_TEST(test_tap_on_gear_opens_settings);
    RUN_TEST(test_shows_demo_location_by_default);
    RUN_TEST(test_shows_location_name);
    RUN_TEST(test_direction_is_from_viewer_to_aircraft);
    RUN_TEST(test_source_is_configured_at_setup);
    RUN_TEST(test_new_location_applies_on_close_and_is_saved);
    RUN_TEST(test_close_without_change_keeps_flights);
    RUN_TEST(test_connected_network_moves_location);
    RUN_TEST(test_saved_settings_are_used);
    RUN_TEST(test_source_gets_networks);
    RUN_TEST(test_edits_are_saved_and_win);
    RUN_TEST(test_restore_forgets_saved_lists);
    RUN_TEST(test_greeting_then_flights);
    RUN_TEST(test_greeting_uses_given_wording);
    RUN_TEST(test_greeting_waits_for_an_answer);
    RUN_TEST(test_tap_skips_greeting);
    RUN_TEST(test_santa_on_christmas_eve);
    RUN_TEST(test_moon_sleeps_and_tap_wakes);
    RUN_TEST(test_quiet_hours_turn_screen_off);
    RUN_TEST(test_changing_quiet_hours_in_settings);
    RUN_TEST(test_off_time_set_in_settings_works);
    RUN_TEST(test_no_fetching_while_updating);
    return UNITY_END();
}
