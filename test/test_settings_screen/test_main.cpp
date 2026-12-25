// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the settings screens, driven by clicking their buttons.
 */
#include <lvgl.h>
#include <unity.h>

#include <cstring>  // strcmp, strcpy

#include "app/quiet_hours.h"
#include "app/settings.h"
#include "app/address_book.h"
#include "app/settings_screen.h"
#include "app/flight_source.h"
#include "platform/fake/fake_network_scanner.h"
#include "app/strings.h"
#include "platform/fake/fake_updater.h"
#include "platform/fake/hal_fake.h"
#include "app/hal.h"

static AddressBook g_book;
static UserPrefs g_prefs;
static bool g_changed;
static int g_closed;
static int g_brightness;
static lv_obj_t* g_home;
static FakeNetworkScanner g_scanner;

/** A flight source that only reports network status. */
class StatusSource : public FlightSource {
public:
    int connected = -1;  ///< Network in use.
    int failed = -1;     ///< Network that couldn't be joined.
    void request_refresh() override {}
    FetchStatus poll(Flight*, size_t, size_t*) override { return FetchStatus::kNothingNew; }
    int connected_network() const override { return connected; }
    bool network_failed(int index) const override { return index == failed; }
};

static StatusSource g_status;

/** Reopens the menu with a source that reports network status, then goes to the Wi-Fi page. */
static void open_wifi_with_status();

static void on_brightness(uint8_t percent) { g_brightness = percent; }
static void on_close() { ++g_closed; }

static void add_location(const char* name, double lat, double lon) {
    LocationEntry e{};
    strcpy(e.name, name);
    e.lat_deg = lat;
    e.lon_deg = lon;
    book_put_location(g_book, -1, e, g_prefs);
}

static void add_network(const char* name, const char* location) {
    NetworkEntry e{};
    strcpy(e.name, name);
    strcpy(e.password, "password1");
    strcpy(e.location, location);
    book_put_network(g_book, -1, e, g_prefs);
}

void setUp() {
    fake_hal_reset();
    lv_init();
    lv_tick_set_cb(hal_get_tick_ms);  // so LVGL timers follow the fake clock
    hal_init_display_and_input();
    g_home = lv_screen_active();
    g_prefs = prefs_defaults();
    g_prefs.miles = false;  // these tests work from 10 km, whatever a new board starts with
    g_prefs.radius_km = 10;
    g_book = book_empty();
    add_location("Home", 1, 2);
    add_location("Office", 3, 4);
    add_network("HomeNet", "Home");
    add_network("WorkNet", "Office");
    g_scanner = FakeNetworkScanner{};
    g_changed = false;
    g_closed = 0;
    g_brightness = -1;
    settings_screen_reset();
    settings_screen_open(SettingsContext{&g_book, &g_prefs, &g_changed, &g_scanner, on_brightness, on_close});
    lv_timer_handler();
}

void tearDown() { lv_deinit(); }

/** First label under @p obj showing @p text, or nullptr. */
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

static bool shows(const char* text) { return find_label(lv_screen_active(), text) != nullptr; }

/** Clicks the button holding the label @p text, searching inside @p from. */
static void click_in(lv_obj_t* from, const char* text) {
    lv_obj_t* obj = find_label(from, text);
    TEST_ASSERT_NOT_NULL_MESSAGE(obj, text);
    while (obj != nullptr && !lv_obj_check_type(obj, &lv_button_class)) {
        obj = lv_obj_get_parent(obj);
    }
    TEST_ASSERT_NOT_NULL_MESSAGE(obj, "label is not in a button");
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    lv_timer_handler();
}

static void click(const char* text) { click_in(lv_screen_active(), text); }

/** Clicks "+" or "-" on the Display row titled @p title. */
static void click_step(const char* title, const char* sign) {
    lv_obj_t* label = find_label(lv_screen_active(), title);
    TEST_ASSERT_NOT_NULL_MESSAGE(label, title);
    click_in(lv_obj_get_parent(label), sign);
}

static void open_wifi_with_status() {
    settings_screen_reset();
    SettingsContext context{&g_book, &g_prefs, &g_changed, &g_scanner, on_brightness, on_close};
    context.source = &g_status;
    settings_screen_open(context);
    lv_timer_handler();
    click(strings::kWifi);
}

/** The network in use and one that failed are marked; the others say nothing. */
void test_wifi_page_shows_status() {
    g_status = StatusSource{};
    g_status.connected = 0;
    g_status.failed = 1;

    open_wifi_with_status();

    TEST_ASSERT_TRUE(shows(strings::kConnected));
    TEST_ASSERT_TRUE(shows(strings::kJoinFailed));
}

/** After an unapplied edit the source's positions may not match the list: show no marks. */
void test_wifi_status_hidden_after_edit() {
    g_status = StatusSource{};
    g_status.connected = 0;
    g_changed = true;

    open_wifi_with_status();

    TEST_ASSERT_FALSE(shows(strings::kConnected));
}

/** The menu lists the three pages, and back returns to the screen that opened it. */
void test_menu_and_back() {
    TEST_ASSERT_TRUE(settings_screen_is_open());
    TEST_ASSERT_TRUE(shows(strings::kWifi));
    TEST_ASSERT_TRUE(shows(strings::kLocation));
    TEST_ASSERT_TRUE(shows(strings::kDisplay));

    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_FALSE(settings_screen_is_open());
    TEST_ASSERT_EQUAL_PTR(g_home, lv_screen_active());
    TEST_ASSERT_EQUAL_INT(1, g_closed);
}

/** Picking a network records it; Auto clears it. Back from a page returns to the menu. */
void test_pick_network() {
    click(strings::kWifi);
    TEST_ASSERT_TRUE(shows(strings::kAuto));
    click("WorkNet");
    TEST_ASSERT_EQUAL_STRING("WorkNet", g_prefs.network);
    click(strings::kAuto);
    TEST_ASSERT_EQUAL_STRING("", g_prefs.network);

    click(LV_SYMBOL_LEFT);
    TEST_ASSERT_TRUE(shows(strings::kDisplay));
    TEST_ASSERT_EQUAL_INT(0, g_closed);
}

/** Picking a location records it; Match Wi-Fi clears it. */
void test_pick_location() {
    click(strings::kLocation);
    click("Office");
    TEST_ASSERT_EQUAL_STRING("Office", g_prefs.location);
    click(strings::kMatchWifi);
    TEST_ASSERT_EQUAL_STRING("", g_prefs.location);
}

/** The selected row has a tick, and only that row. */
void test_tick_marks_selection() {
    click(strings::kLocation);
    click("Office");

    lv_obj_t* tick = find_label(lv_screen_active(), LV_SYMBOL_OK);
    TEST_ASSERT_NOT_NULL(tick);
    TEST_ASSERT_NOT_NULL(find_label(lv_obj_get_parent(tick), "Office"));
}

/** + and - change radius and card time, shown with their units. */
void test_display_values() {
    click(strings::kDisplay);
    TEST_ASSERT_TRUE(shows("10 km"));
    click_step(strings::kRadius, "+");
    TEST_ASSERT_EQUAL_UINT8(15, g_prefs.radius_km);
    TEST_ASSERT_TRUE(shows("15 km"));
    click_step(strings::kCardTime, "+");
    TEST_ASSERT_TRUE(shows("5 s"));
}

/** Brightness is applied as it is changed. */
void test_brightness_applies_at_once() {
    click(strings::kDisplay);
    click_step(strings::kBrightness, "-");

    TEST_ASSERT_EQUAL_INT(80, g_brightness);
    TEST_ASSERT_TRUE(shows("80%"));
}

/** Presses @p sign on the time page's row titled @p title, as a tap or a held repeat. */
static void press_time(const char* title, const char* sign, lv_event_code_t how = LV_EVENT_SHORT_CLICKED) {
    lv_obj_t* label = find_label(lv_screen_active(), title);
    TEST_ASSERT_NOT_NULL_MESSAGE(label, title);
    lv_obj_send_event(lv_obj_get_parent(find_label(lv_obj_get_parent(label), sign)), how, nullptr);
    lv_timer_handler();
}

/** Each screen time has its own hour, minute and AM/PM. */
void test_screen_times() {
    click(strings::kDisplay);
    TEST_ASSERT_TRUE(shows(strings::kNever));
    click(strings::kScreenOffAt);
    press_time(strings::kHour, "+");  // from Never, starts at 10 PM
    TEST_ASSERT_EQUAL_UINT16(22 * 60, g_prefs.screen_off_minute);
    press_time(strings::kHour, "+");
    press_time(strings::kMinute, "-");  // wraps within the hour
    TEST_ASSERT_EQUAL_UINT16(23 * 60 + 59, g_prefs.screen_off_minute);
    press_time(strings::kMinute, "+", LV_EVENT_LONG_PRESSED_REPEAT);  // holding repeats
    TEST_ASSERT_EQUAL_UINT16(23 * 60, g_prefs.screen_off_minute);
    press_time(strings::kAmPm, "+");
    TEST_ASSERT_EQUAL_UINT16(11 * 60, g_prefs.screen_off_minute);
    TEST_ASSERT_TRUE(shows(strings::kAm));
    click(strings::kNever);
    TEST_ASSERT_EQUAL_UINT16(quiet::kNever, g_prefs.screen_off_minute);
    TEST_ASSERT_EQUAL_UINT16(7 * 60, g_prefs.screen_on_minute);
}

/** The time pages say what time the board thinks it is, and keep it current. */
void test_time_now() {
    click(strings::kDisplay);
    click(strings::kScreenOffAt);
    char text[48];
    snprintf(text, sizeof(text), strings::kTimeNowFmt, strings::kTimeUnknown);
    TEST_ASSERT_TRUE(shows(text));
    fake_hal_set_utc(1798131600u);  // noon Eastern
    fake_hal_set_tick_ms(2000);
    lv_timer_handler();
    snprintf(text, sizeof(text), strings::kTimeNowFmt, "12:00 PM");
    TEST_ASSERT_TRUE(shows(text));
    click(LV_SYMBOL_LEFT);
    TEST_ASSERT_FALSE(shows(text));  // not on the Display page
}

/** Going to a time page and back leaves the Display page where it was scrolled to. */
void test_display_keeps_its_scroll() {
    click(strings::kDisplay);
    const auto list = [] {
        return lv_obj_get_parent(lv_obj_get_parent(find_label(lv_screen_active(), strings::kScreenOnAt)));
    };
    lv_obj_update_layout(lv_screen_active());
    lv_obj_scroll_by(list(), 0, -lv_obj_get_scroll_bottom(list()), LV_ANIM_OFF);
    const int32_t before = lv_obj_get_scroll_y(list());
    TEST_ASSERT_TRUE(before > 0);
    click(strings::kScreenOnAt);
    click(LV_SYMBOL_LEFT);
    lv_obj_update_layout(lv_screen_active());
    TEST_ASSERT_EQUAL_INT(before, lv_obj_get_scroll_y(list()));
}

static FakeUpdater g_updater;

/** Opens settings with an updater, as a board that can update over Wi-Fi does. */
static void open_with_updater() {
    settings_screen_reset();
    g_updater = FakeUpdater{};
    SettingsContext context{&g_book, &g_prefs, &g_changed, &g_scanner, on_brightness, on_close};
    context.updater = &g_updater;
    settings_screen_open(context);
    lv_timer_handler();
}

/** Without an updater there is no Update row. */
void test_no_update_row_without_updater() { TEST_ASSERT_FALSE(shows(strings::kUpdate)); }

/** The Update page serves only while it is open, and shows where to go and the code. */
void test_update_page() {
    open_with_updater();
    g_updater.next.state = UpdateState::kReady;
    strcpy(g_updater.next.address, "192.168.1.9");
    strcpy(g_updater.next.code, "4321");
    strcpy(g_updater.next.version, "abc123");
    TEST_ASSERT_EQUAL_INT(0, g_updater.starts);
    click(strings::kUpdate);
    TEST_ASSERT_EQUAL_INT(1, g_updater.starts);
    TEST_ASSERT_TRUE(shows("http://192.168.1.9"));
    TEST_ASSERT_TRUE(shows("4321"));
    click(LV_SYMBOL_LEFT);
    TEST_ASSERT_EQUAL_INT(1, g_updater.stops);
    TEST_ASSERT_TRUE(shows(strings::kWifi));
}

/** While an upload is arriving the page cannot be left, so it isn't cut off. */
void test_no_leaving_mid_upload() {
    open_with_updater();
    g_updater.next.state = UpdateState::kReceiving;
    g_updater.next.received_kb = 512;
    click(strings::kUpdate);
    click(LV_SYMBOL_LEFT);
    TEST_ASSERT_EQUAL_INT(0, g_updater.stops);
    TEST_ASSERT_FALSE(shows(strings::kWifi));
}

/** Switching to miles shows the radius in miles. */
void test_units() {
    click(strings::kDisplay);
    click_step(strings::kUnits, "+");

    TEST_ASSERT_TRUE(g_prefs.miles);
    TEST_ASSERT_TRUE(shows("5 mi"));  // 10 km snaps to a round number of miles
    click_step(strings::kUnits, "-");
    TEST_ASSERT_FALSE(g_prefs.miles);
}

/** Every page's content fits the screen's width. */
void test_rows_fit_the_screen() {
    click(strings::kDisplay);
    lv_obj_t* label = find_label(lv_screen_active(), strings::kBrightness);
    lv_obj_update_layout(lv_screen_active());
    lv_area_t row;
    lv_obj_get_coords(lv_obj_get_parent(label), &row);

    TEST_ASSERT_TRUE(row.x2 < lv_display_get_horizontal_resolution(nullptr));
    TEST_ASSERT_TRUE(row.y2 < lv_display_get_vertical_resolution(nullptr));
}

/** First object of a class under @p obj, or nullptr. */
static lv_obj_t* find_class(lv_obj_t* obj, const lv_obj_class_t* wanted) {
    if (lv_obj_check_type(obj, wanted)) {
        return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        lv_obj_t* found = find_class(lv_obj_get_child(obj, static_cast<int32_t>(i)), wanted);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

/** Types @p text on the keyboard page and presses OK. */
static void type(const char* text) {
    lv_obj_t* area = find_class(lv_screen_active(), &lv_textarea_class);
    lv_obj_t* keys = find_class(lv_screen_active(), &lv_keyboard_class);
    TEST_ASSERT_NOT_NULL_MESSAGE(area, "no text box");
    TEST_ASSERT_NOT_NULL_MESSAGE(keys, "no keyboard");
    lv_textarea_set_text(area, text);
    lv_obj_send_event(keys, LV_EVENT_READY, nullptr);
    lv_timer_handler();
}

/** Clicks the pencil on the row named @p name. */
static void edit(const char* name) {
    lv_obj_t* label = find_label(lv_screen_active(), name);
    TEST_ASSERT_NOT_NULL_MESSAGE(label, name);
    click_in(lv_obj_get_parent(lv_obj_get_parent(label)), LV_SYMBOL_EDIT);
}

/** Lets the scan page notice that the scan has finished. */
static void finish_scan() {
    g_scanner.finish({"Cafe", "Library"});
    fake_hal_set_tick_ms(hal_get_tick_ms() + 1000);
    lv_timer_handler();
    lv_timer_handler();
}

/** Scan, pick, type the password, choose a usual location, save. */
void test_add_network() {
    click(strings::kWifi);
    click(strings::kAddNetwork);
    TEST_ASSERT_TRUE(shows(strings::kScanning));
    TEST_ASSERT_EQUAL_INT(1, g_scanner.started);
    finish_scan();
    click("Cafe");
    type("latte-please");
    click(strings::kUsualLocation);
    click("Office");
    click(strings::kSave);

    TEST_ASSERT_EQUAL_UINT8(3, g_book.network_count);
    TEST_ASSERT_EQUAL_STRING("Cafe", g_book.networks[2].name);
    TEST_ASSERT_EQUAL_STRING("latte-please", g_book.networks[2].password);
    TEST_ASSERT_EQUAL_STRING("Office", g_book.networks[2].location);
    TEST_ASSERT_TRUE(g_changed);
    TEST_ASSERT_TRUE(shows("Cafe"));
}

/** Changing a saved network's name offers the scan too, and keeps the password. */
void test_rename_from_scan() {
    click(strings::kWifi);
    edit("WorkNet");
    click(strings::kName);
    TEST_ASSERT_TRUE(shows(strings::kScanning));
    finish_scan();
    click("Library");
    TEST_ASSERT_TRUE(shows(strings::kSave));  // back on the form, not asked for the password
    click(strings::kSave);

    TEST_ASSERT_EQUAL_STRING("Library", g_book.networks[1].name);
    TEST_ASSERT_EQUAL_STRING("password1", g_book.networks[1].password);
}

/** Back from that list returns to the network, not to the Wi-Fi page. */
void test_back_from_rename_scan() {
    click(strings::kWifi);
    edit("WorkNet");
    click(strings::kName);
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_TRUE(shows(strings::kSave));
}

/** A network the scan can't see is typed in by name. */
void test_add_hidden_network() {
    click(strings::kWifi);
    click(strings::kAddNetwork);
    click(strings::kOtherNetwork);
    type("Hidden");
    type("password9");
    click(strings::kSave);

    TEST_ASSERT_EQUAL_STRING("Hidden", g_book.networks[2].name);
}

/** A refused entry says why and is not saved. */
void test_short_password_is_explained() {
    click(strings::kWifi);
    click(strings::kAddNetwork);
    click(strings::kOtherNetwork);
    type("Hidden");
    type("short");
    click(strings::kSave);

    TEST_ASSERT_TRUE(shows(strings::kErrorShortPassword));
    TEST_ASSERT_EQUAL_UINT8(2, g_book.network_count);
}

/** The password is hidden until the eye is tapped. */
void test_show_password() {
    click(strings::kWifi);
    edit("HomeNet");
    click(strings::kPassword);
    lv_obj_t* area = find_class(lv_screen_active(), &lv_textarea_class);
    TEST_ASSERT_TRUE(lv_textarea_get_password_mode(area));

    click(LV_SYMBOL_EYE_OPEN);

    area = find_class(lv_screen_active(), &lv_textarea_class);
    TEST_ASSERT_FALSE(lv_textarea_get_password_mode(area));
}

/** Name, latitude and longitude are asked for in turn, the numbers on a number pad. */
void test_add_location() {
    click(strings::kLocation);
    click(strings::kAddLocation);
    type("Cabin");
    lv_obj_t* keys = find_class(lv_screen_active(), &lv_keyboard_class);
    TEST_ASSERT_EQUAL_INT(LV_KEYBOARD_MODE_NUMBER, lv_keyboard_get_mode(keys));
    type("12.5");
    type("-45.25");
    click(strings::kSave);

    TEST_ASSERT_EQUAL_UINT8(3, g_book.location_count);
    TEST_ASSERT_EQUAL_STRING("Cabin", g_book.locations[2].name);
    TEST_ASSERT_EQUAL_FLOAT(12.5f, static_cast<float>(g_book.locations[2].lat_deg));
    TEST_ASSERT_EQUAL_FLOAT(-45.25f, static_cast<float>(g_book.locations[2].lon_deg));
}

/** Text that isn't a number is refused. */
void test_bad_latitude_is_explained() {
    click(strings::kLocation);
    click(strings::kAddLocation);
    type("Cabin");
    type("1.2.3");
    type("4");
    click(strings::kSave);

    TEST_ASSERT_TRUE(shows(strings::kErrorLatitude));
    TEST_ASSERT_EQUAL_UINT8(2, g_book.location_count);
}

/** The pencil edits an entry; nothing changes until Save. */
void test_edit_location_and_cancel() {
    click(strings::kLocation);
    edit("Office");
    click(strings::kName);
    type("Studio");
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_EQUAL_STRING("Office", g_book.locations[1].name);
    TEST_ASSERT_FALSE(g_changed);

    edit("Office");
    click(strings::kName);
    type("Studio");
    click(strings::kSave);

    TEST_ASSERT_EQUAL_STRING("Studio", g_book.locations[1].name);
    TEST_ASSERT_EQUAL_STRING("Studio", g_book.networks[1].location);
}

/** Delete needs a second tap. */
void test_delete() {
    click(strings::kWifi);
    edit("WorkNet");
    click(strings::kDelete);
    TEST_ASSERT_EQUAL_UINT8(2, g_book.network_count);

    click(strings::kDeleteAgain);

    TEST_ASSERT_EQUAL_UINT8(1, g_book.network_count);
    TEST_ASSERT_TRUE(g_changed);
}

/** Reopens the menu with a preloaded book to restore. */
static void reopen_with_defaults(const AddressBook* defaults) {
    click(LV_SYMBOL_LEFT);
    settings_screen_open(SettingsContext{&g_book, &g_prefs, &g_changed, &g_scanner, on_brightness, on_close,
                                         defaults});
    lv_timer_handler();
}

/** Without preloaded entries there is nothing to restore. */
void test_no_restore_without_defaults() { TEST_ASSERT_FALSE(shows(strings::kRestore)); }

/** Restore needs a second tap, then brings the lists and both choices back. */
void test_restore_preloaded_lists() {
    static AddressBook defaults;
    defaults = g_book;
    book_remove_network(g_book, 0, g_prefs);
    strcpy(g_prefs.location, "Office");
    g_prefs.radius_km = 30;
    reopen_with_defaults(&defaults);

    click(strings::kRestore);
    TEST_ASSERT_EQUAL_UINT8(1, g_book.network_count);
    click(strings::kRestoreAgain);

    TEST_ASSERT_EQUAL_UINT8(2, g_book.network_count);
    TEST_ASSERT_EQUAL_STRING("", g_prefs.location);
    TEST_ASSERT_EQUAL_STRING("", g_prefs.network);
    TEST_ASSERT_EQUAL_UINT8(30, g_prefs.radius_km);  // display settings are kept
    TEST_ASSERT_TRUE(g_changed);
}

/** Leaving the menu forgets the first tap. */
void test_restore_confirmation_is_dropped_on_leaving() {
    static AddressBook defaults;
    defaults = g_book;
    reopen_with_defaults(&defaults);

    click(strings::kRestore);
    click(strings::kWifi);
    click(LV_SYMBOL_LEFT);

    TEST_ASSERT_TRUE(shows(strings::kRestore));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests.
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_menu_and_back);
    RUN_TEST(test_pick_network);
    RUN_TEST(test_pick_location);
    RUN_TEST(test_tick_marks_selection);
    RUN_TEST(test_display_values);
    RUN_TEST(test_brightness_applies_at_once);
    RUN_TEST(test_units);
    RUN_TEST(test_screen_times);
    RUN_TEST(test_time_now);
    RUN_TEST(test_no_update_row_without_updater);
    RUN_TEST(test_update_page);
    RUN_TEST(test_no_leaving_mid_upload);
    RUN_TEST(test_display_keeps_its_scroll);
    RUN_TEST(test_rows_fit_the_screen);
    RUN_TEST(test_add_network);
    RUN_TEST(test_wifi_page_shows_status);
    RUN_TEST(test_wifi_status_hidden_after_edit);
    RUN_TEST(test_rename_from_scan);
    RUN_TEST(test_back_from_rename_scan);
    RUN_TEST(test_add_hidden_network);
    RUN_TEST(test_short_password_is_explained);
    RUN_TEST(test_show_password);
    RUN_TEST(test_add_location);
    RUN_TEST(test_bad_latitude_is_explained);
    RUN_TEST(test_edit_location_and_cancel);
    RUN_TEST(test_delete);
    RUN_TEST(test_no_restore_without_defaults);
    RUN_TEST(test_restore_preloaded_lists);
    RUN_TEST(test_restore_confirmation_is_dropped_on_leaving);
    return UNITY_END();
}
