// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file settings_screen.cpp
 * @brief Settings pages and editors. See settings_screen.h.
 */
#include "app/settings_screen.h"

#include <lvgl.h>

#include <cstdint>  // intptr_t
#include <cmath>    // NAN, isnan
#include <cstdio>   // snprintf
#include <cstdlib>  // strtod
#include <cstring>  // strcmp, strncpy

#include "app/flight_card.h"  // units::kMilesPerKm
#include "app/hal.h"
#include "app/local_time.h"
#include "app/quiet_hours.h"
#include "app/strings.h"
#include "app/theme.h"

namespace {

/** Which page is showing. */
enum class Page {
    kMenu,
    kWifi,
    kLocation,
    kDisplay,
    kScan,          ///< Networks in range.
    kNetworkForm,   ///< One network's fields.
    kLocationForm,  ///< One location's fields.
    kPickUsual,     ///< Choosing a network's usual location.
    kKeyboard,      ///< Typing one field.
    kTime,          ///< The screen-off or screen-on time.
    kUpdate,        ///< Update over Wi-Fi.
};

/** What the keyboard page is typing. */
enum class Input { kNetworkName, kPassword, kLocationName, kLatitude, kLongitude };

/** How often the scan page asks whether the scan has finished, in ms. */
constexpr uint32_t kScanPollMs = 500;
constexpr uint32_t kClockPollMs = 1000;  ///< How often "Time now" is refreshed.
constexpr uint32_t kUpdatePollMs = 500;  ///< How often the Update page is refreshed.

/** The values on the Display page. */
enum class Field { kRadius, kCardTime, kBrightness, kUnits };

/** One part of a time of day. */
enum class TimePart { kHour, kMinute, kAmPm };

/** Sizes for one class of screen. */
struct Metrics {
    const lv_font_t* font;  ///< Rows and titles.
    int32_t pad;            ///< Screen margin and gap between rows.
    int32_t row_height;     ///< Height of a row and of the header.
    int32_t button_width;   ///< Width of back, minus and plus.
    int32_t value_width;    ///< Room for a value between minus and plus.
    int32_t radius;         ///< Corner radius.
};

constexpr Metrics kSmallScreen{&lv_font_montserrat_14, 6, 40, 40, 62, 8};
constexpr Metrics kLargeScreen{&lv_font_montserrat_24, 14, 72, 76, 130, 14};

/** Screens at least this wide get the large sizes. */
constexpr int32_t kLargeScreenWidth = 600;

/** Longest value text, such as "50 km". */
constexpr size_t kValueSize = 16;

SettingsContext s_context{};        ///< Set by settings_screen_open().
lv_obj_t* s_screen = nullptr;       ///< The page showing, or nullptr when closed.
lv_obj_t* s_previous = nullptr;     ///< The screen to go back to.
Page s_page = Page::kMenu;          ///< Which page s_screen is.
lv_obj_t* s_list = nullptr;         ///< Its scrolling rows; null on the keyboard.
BookView s_view{};                  ///< The book as lists, rebuilt for each page.
NetworkEntry s_network{};           ///< Draft of the network being edited.
LocationEntry s_location{};         ///< Draft of the location being edited.
int s_index = -1;                   ///< Entry the draft replaces, or -1 for a new one.
bool s_new = false;                 ///< Still asking a new entry's fields one after another.
Input s_input = Input::kNetworkName;  ///< What the keyboard page is for.
const char* s_error = nullptr;      ///< Why the last Save was refused.
bool s_confirm_delete = false;      ///< Delete has been tapped once.
bool s_confirm_restore = false;     ///< Restore has been tapped once.
bool s_show_password = false;       ///< The eye on the password page.
ScanList s_scan{};                  ///< Result of the latest scan.
bool s_scanning = false;            ///< A scan is running.
lv_timer_t* s_timer = nullptr;      ///< Polls the scan while the scan page is up.
bool s_setting_off = true;          ///< The time page is for going off, not coming on.
lv_obj_t* s_time_values[3] = {};    ///< The time page's texts, in TimePart order.
lv_obj_t* s_clock = nullptr;        ///< The current time, at the foot of the time pages.
int32_t s_display_scroll = 0;       ///< Where the Display page was left for a time page.
lv_obj_t* s_update_texts[4] = {};   ///< Address, code, progress and version on the Update page.

void show_page(Page page);
void on_back(lv_event_t* event);
void set_choice(char (&field)[settings_cfg::kNameSize], const char* name);
void choose_network_name();

/** @return The sizes for this display. */
const Metrics& metrics() {
    return lv_display_get_horizontal_resolution(nullptr) >= kLargeScreenWidth ? kLargeScreen : kSmallScreen;
}

/**
 * @brief Adds a label.
 *
 * @param parent  Where.
 * @param text    What it says.
 * @param color   Text colour.
 * @return The label.
 */
lv_obj_t* add_text(lv_obj_t* parent, const char* text, uint32_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, metrics().font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

/**
 * @brief Styles an object as a tile holding a horizontal row.
 *
 * @param obj  Button or plain object.
 */
void style_tile(lv_obj_t* obj) {
    const Metrics& m = metrics();
    lv_obj_set_style_bg_color(obj, lv_color_hex(theme::kTile), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, m.radius, 0);
    lv_obj_set_style_pad_ver(obj, 0, 0);
    lv_obj_set_style_pad_hor(obj, m.pad, 0);
    lv_obj_set_style_pad_column(obj, m.pad, 0);
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

/**
 * @brief Adds a square-ish button with a centred symbol.
 *
 * @param parent  Where.
 * @param text    Its symbol.
 * @param on_tap  Click handler.
 * @param data    Value passed to the handler.
 * @return The button.
 */
lv_obj_t* add_small_button(lv_obj_t* parent, const char* text, lv_event_cb_t on_tap, intptr_t data) {
    const Metrics& m = metrics();
    lv_obj_t* button = lv_button_create(parent);
    style_tile(button);
    lv_obj_set_style_bg_color(button, lv_color_hex(theme::kBackground), 0);
    lv_obj_set_style_pad_hor(button, 0, 0);
    lv_obj_set_size(button, m.button_width, m.row_height - m.pad);
    lv_obj_set_flex_align(button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (on_tap != nullptr) {  // else the caller attaches its own
        lv_obj_add_event_cb(button, on_tap, LV_EVENT_CLICKED, reinterpret_cast<void*>(data));
    }
    add_text(button, text, theme::kAccent);
    return button;
}

/**
 * @brief Adds a full-width tappable row: name on the left, a note or tick on the right.
 *
 * @param list    The page's list.
 * @param name    Row text.
 * @param note    Right-hand text, or nullptr for none.
 * @param on_tap  Click handler.
 * @param data    Value passed to the handler.
 */
void add_row(lv_obj_t* list, const char* name, const char* note, lv_event_cb_t on_tap, intptr_t data) {
    lv_obj_t* row = lv_button_create(list);
    style_tile(row);
    lv_obj_set_size(row, lv_pct(100), metrics().row_height);
    lv_obj_add_event_cb(row, on_tap, LV_EVENT_CLICKED, reinterpret_cast<void*>(data));
    lv_obj_t* label = add_text(row, name, theme::kText);
    lv_obj_set_flex_grow(label, 1);  // pushes the note to the right
    if (note != nullptr) {
        add_text(row, note, theme::kMuted);
    }
}

/**
 * @brief Adds a pickable row with a pencil beside it.
 *
 * @param list    The page's list.
 * @param name    Entry name.
 * @param ticked  Whether it is the current choice.
 * @param on_pick Click handler for the row.
 * @param on_edit Click handler for the pencil.
 * @param data    Entry index, passed to both.
 * @param status  Network status to note on the row, or nullptr.
 * @param color   Its colour.
 */
void add_entry_row(lv_obj_t* list, const char* name, bool ticked, lv_event_cb_t on_pick, lv_event_cb_t on_edit,
                   intptr_t data, const char* status = nullptr, uint32_t color = theme::kMuted) {
    const Metrics& m = metrics();
    lv_obj_t* line = lv_obj_create(list);
    style_tile(line);
    lv_obj_set_style_bg_opa(line, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_hor(line, 0, 0);
    lv_obj_set_size(line, lv_pct(100), m.row_height);
    add_row(line, name, ticked ? LV_SYMBOL_OK : nullptr, on_pick, data);
    lv_obj_t* row = lv_obj_get_child(line, 0);
    lv_obj_set_width(row, 0);
    lv_obj_set_flex_grow(row, 1);  // the pencil takes what it needs, the row the rest
    if (status != nullptr) {
        lv_obj_move_to_index(add_text(row, status, color), 1);  // after the name, before the tick
    }
    lv_obj_t* pencil = add_small_button(line, LV_SYMBOL_EDIT, on_edit, data);
    lv_obj_set_style_bg_color(pencil, lv_color_hex(theme::kTile), 0);
    lv_obj_set_height(pencil, m.row_height);
}

/** Puts the draft of network @p index (-1 for new) up for editing. */
void start_network(int index) {
    s_index = index;
    s_network = index >= 0 ? s_context.book->networks[index] : NetworkEntry{};
    s_new = index < 0;
    s_error = nullptr;
    s_confirm_delete = false;
}

/** Likewise for a location; a new one has no coordinates yet. */
void start_location(int index) {
    s_index = index;
    s_location = index >= 0 ? s_context.book->locations[index] : LocationEntry{{}, NAN, NAN};
    s_new = index < 0;
    s_error = nullptr;
    s_confirm_delete = false;
}

/** Opens the keyboard page for one field. */
void ask(Input input) {
    s_input = input;
    s_show_password = false;
    show_page(Page::kKeyboard);
}

void on_edit_network(lv_event_t* event) {
    start_network(static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event))));
    s_new = false;
    show_page(Page::kNetworkForm);
}

void on_edit_location(lv_event_t* event) {
    start_location(static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event))));
    show_page(Page::kLocationForm);
}

/** Picks the draft's name: from a scan, or by typing it if there is no scanner. */
void choose_network_name() {
    if (s_context.scanner == nullptr) {
        ask(Input::kNetworkName);
        return;
    }
    s_scan.count = 0;
    s_scanning = true;
    s_context.scanner->start_scan();
    show_page(Page::kScan);
}

/** "+ Add a network": starts a draft and asks for its name. */
void on_add_network(lv_event_t* /*event*/) {
    start_network(-1);
    choose_network_name();
}

void on_add_location(lv_event_t* /*event*/) {
    start_location(-1);
    ask(Input::kLocationName);
}

/** A network found by the scan, or -1 to type its name. */
void on_scan_row(lv_event_t* event) {
    const intptr_t i = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    if (i < 0) {
        ask(Input::kNetworkName);
        return;
    }
    set_choice(s_network.name, s_scan.names[i]);
    if (s_new) {
        ask(Input::kPassword);
    } else {
        show_page(Page::kNetworkForm);  // renaming: the password is already there
    }
}

/** Timer on the scan page: redraws once the scan is done. */
void on_scan_poll(lv_timer_t* /*timer*/) {
    if (s_scanning && s_context.scanner->scan_result(&s_scan)) {
        s_scanning = false;
        show_page(Page::kScan);
    }
}

void build_scan(lv_obj_t* list) {
    if (s_scanning) {
        add_text(list, strings::kScanning, theme::kMuted);
    }
    for (size_t i = 0; !s_scanning && i < s_scan.count; ++i) {
        add_row(list, s_scan.names[i], nullptr, on_scan_row, static_cast<intptr_t>(i));
    }
    add_row(list, strings::kOtherNetwork, nullptr, on_scan_row, -1);
}

/** Parses a typed coordinate; anything but one number is NaN ("not given"). */
double parse_coordinate(const char* text) {
    char* end = nullptr;
    const double value = strtod(text, &end);
    return (end != text && *end == '\0') ? value : NAN;
}

/** OK on the keyboard: keep the text in the draft and go on. */
void on_typed(lv_event_t* event) {
    lv_obj_t* area = static_cast<lv_obj_t*>(lv_event_get_user_data(event));
    const char* text = lv_textarea_get_text(area);
    switch (s_input) {
        case Input::kNetworkName:
            set_choice(s_network.name, text);
            if (s_new) {
                ask(Input::kPassword);
            } else {
                show_page(Page::kNetworkForm);
            }
            break;
        case Input::kPassword:
            strncpy(s_network.password, text, sizeof(s_network.password) - 1);
            s_network.password[sizeof(s_network.password) - 1] = '\0';
            s_new = false;
            show_page(Page::kNetworkForm);
            break;
        case Input::kLocationName:
            set_choice(s_location.name, text);
            if (s_new) {
                ask(Input::kLatitude);
            } else {
                show_page(Page::kLocationForm);
            }
            break;
        case Input::kLatitude:
            s_location.lat_deg = parse_coordinate(text);
            if (s_new) {
                ask(Input::kLongitude);
            } else {
                show_page(Page::kLocationForm);
            }
            break;
        case Input::kLongitude:
            s_location.lon_deg = parse_coordinate(text);
            s_new = false;
            show_page(Page::kLocationForm);
            break;
    }
}

/** Leaving the keyboard without OK: back to the form, or to the list while adding. */
void leave_keyboard() {
    const bool network = s_input == Input::kNetworkName || s_input == Input::kPassword;
    if (s_new) {
        show_page(network ? Page::kWifi : Page::kLocation);
    } else {
        show_page(network ? Page::kNetworkForm : Page::kLocationForm);
    }
}

void on_keyboard_cancel(lv_event_t* /*event*/) { leave_keyboard(); }

/** The eye: show or hide what is being typed. */
void on_show_password(lv_event_t* event) {
    lv_obj_t* button = static_cast<lv_obj_t*>(lv_event_get_current_target(event));
    lv_obj_t* area = static_cast<lv_obj_t*>(lv_obj_get_user_data(button));
    s_show_password = !s_show_password;
    lv_textarea_set_password_mode(area, !s_show_password);
    lv_label_set_text(lv_obj_get_child(button, 0), s_show_password ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
}

/** @return The title of the keyboard page. */
const char* input_title() {
    switch (s_input) {
        case Input::kPassword:
            return strings::kPassword;
        case Input::kLatitude:
            return strings::kLatitude;
        case Input::kLongitude:
            return strings::kLongitude;
        default:
            return strings::kName;
    }
}

/** A text box and a keyboard filling the rest of the screen. */
void build_keyboard(lv_obj_t* screen, lv_obj_t* header) {
    const Metrics& m = metrics();
    lv_obj_t* area = lv_textarea_create(screen);
    lv_textarea_set_one_line(area, true);
    lv_obj_set_width(area, lv_pct(100));
    lv_obj_set_style_text_font(area, m.font, 0);

    const bool number = s_input == Input::kLatitude || s_input == Input::kLongitude;
    char text[kValueSize * 2] = "";
    switch (s_input) {
        case Input::kNetworkName:
            lv_textarea_set_max_length(area, settings_cfg::kNameSize - 1);
            lv_textarea_set_text(area, s_network.name);
            break;
        case Input::kPassword:
            lv_textarea_set_max_length(area, book_cfg::kPasswordSize - 1);
            lv_textarea_set_password_mode(area, true);
            lv_textarea_set_text(area, s_network.password);
            break;
        case Input::kLocationName:
            lv_textarea_set_max_length(area, settings_cfg::kNameSize - 1);
            lv_textarea_set_text(area, s_location.name);
            break;
        case Input::kLatitude:
        case Input::kLongitude: {
            const double value = s_input == Input::kLatitude ? s_location.lat_deg : s_location.lon_deg;
            if (!std::isnan(value)) {
                snprintf(text, sizeof(text), strings::kCoordinateFmt, value);
            }
            lv_textarea_set_accepted_chars(area, strings::kCoordinateChars);
            lv_textarea_set_text(area, text);
            break;
        }
    }
    if (s_input == Input::kPassword) {
        lv_obj_t* eye = add_small_button(header, LV_SYMBOL_EYE_OPEN, on_show_password, 0);
        lv_obj_set_user_data(eye, area);  // on_show_password() finds the text box here
    }

    lv_obj_t* keys = lv_keyboard_create(screen);
    if (number) {
        lv_keyboard_set_mode(keys, LV_KEYBOARD_MODE_NUMBER);
    }
    lv_keyboard_set_textarea(keys, area);
    lv_obj_set_width(keys, lv_pct(100));
    lv_obj_set_flex_grow(keys, 1);
    lv_obj_set_style_text_font(keys, m.font, 0);
    lv_obj_add_event_cb(keys, on_typed, LV_EVENT_READY, area);
    lv_obj_add_event_cb(keys, on_keyboard_cancel, LV_EVENT_CANCEL, nullptr);
}

/** A tap on a form field: type it, or pick the usual location. */
void on_field(lv_event_t* event) {
    const intptr_t field = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    if (field < 0) {
        show_page(Page::kPickUsual);
    } else if (static_cast<Input>(field) == Input::kNetworkName) {
        choose_network_name();
    } else {
        ask(static_cast<Input>(field));
    }
}

/** A row on the usual-location list: -1 is none. */
void on_usual_row(lv_event_t* event) {
    const intptr_t i = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    set_choice(s_network.location, i < 0 ? "" : s_context.book->locations[i].name);
    show_page(Page::kNetworkForm);
}

void build_usual(lv_obj_t* list) {
    add_row(list, strings::kNoLocation, s_network.location[0] == '\0' ? LV_SYMBOL_OK : nullptr, on_usual_row, -1);
    for (size_t i = 0; i < s_context.book->location_count; ++i) {
        const char* name = s_context.book->locations[i].name;
        add_row(list, name, strcmp(name, s_network.location) == 0 ? LV_SYMBOL_OK : nullptr, on_usual_row,
                static_cast<intptr_t>(i));
    }
}

/** @return What to say about a refused entry. */
const char* error_text(BookError error) {
    switch (error) {
        case BookError::kNoName:
            return strings::kErrorNoName;
        case BookError::kNameTaken:
            return strings::kErrorNameTaken;
        case BookError::kShortPassword:
            return strings::kErrorShortPassword;
        case BookError::kBadLatitude:
            return strings::kErrorLatitude;
        case BookError::kBadLongitude:
            return strings::kErrorLongitude;
        case BookError::kFull:
            return strings::kErrorFull;
        case BookError::kLastLocation:
            return strings::kErrorLastLocation;
        case BookError::kOk:
            break;
    }
    return nullptr;
}

/** After Save or Delete: back to the list, or stay and say what was wrong. */
void finish_edit(BookError error, Page form, Page list) {
    s_error = error_text(error);
    s_confirm_delete = false;
    if (error == BookError::kOk) {
        *s_context.book_changed = true;
        show_page(list);
    } else {
        show_page(form);
    }
}

void on_save(lv_event_t* /*event*/) {
    if (s_page == Page::kNetworkForm) {
        finish_edit(book_put_network(*s_context.book, s_index, s_network, *s_context.prefs), Page::kNetworkForm,
                    Page::kWifi);
    } else {
        finish_edit(book_put_location(*s_context.book, s_index, s_location, *s_context.prefs),
                    Page::kLocationForm, Page::kLocation);
    }
}

/** Delete asks to be tapped twice. */
void on_delete(lv_event_t* /*event*/) {
    if (!s_confirm_delete) {
        s_confirm_delete = true;
        show_page(s_page);
        return;
    }
    if (s_page == Page::kNetworkForm) {
        book_remove_network(*s_context.book, static_cast<size_t>(s_index), *s_context.prefs);
        finish_edit(BookError::kOk, Page::kNetworkForm, Page::kWifi);
    } else {
        finish_edit(book_remove_location(*s_context.book, static_cast<size_t>(s_index), *s_context.prefs),
                    Page::kLocationForm, Page::kLocation);
    }
}

/** The error line, Save, and Delete for an existing entry. */
void add_form_buttons(lv_obj_t* list) {
    if (s_error != nullptr) {
        add_text(list, s_error, theme::kLocation);
    }
    add_row(list, strings::kSave, LV_SYMBOL_OK, on_save, 0);
    if (s_index >= 0) {
        add_row(list, s_confirm_delete ? strings::kDeleteAgain : strings::kDelete, LV_SYMBOL_TRASH, on_delete, 0);
    }
}

void build_network_form(lv_obj_t* list) {
    add_row(list, strings::kName, s_network.name, on_field, static_cast<intptr_t>(Input::kNetworkName));
    add_row(list, strings::kPassword,
            s_network.password[0] != '\0' ? strings::kHiddenPassword : strings::kNoPassword, on_field,
            static_cast<intptr_t>(Input::kPassword));
    add_row(list, strings::kUsualLocation,
            s_network.location[0] != '\0' ? s_network.location : strings::kNoLocation, on_field, -1);
    add_form_buttons(list);
}

/** Adds a coordinate row, showing "not set" until it has a number. */
void add_coordinate_row(lv_obj_t* list, const char* title, double value, Input input) {
    char text[kValueSize * 2];
    if (std::isnan(value)) {
        snprintf(text, sizeof(text), "%s", strings::kNotSet);
    } else {
        snprintf(text, sizeof(text), strings::kCoordinateFmt, value);
    }
    add_row(list, title, text, on_field, static_cast<intptr_t>(input));
}

void build_location_form(lv_obj_t* list) {
    add_row(list, strings::kName, s_location.name, on_field, static_cast<intptr_t>(Input::kLocationName));
    add_coordinate_row(list, strings::kLatitude, s_location.lat_deg, Input::kLatitude);
    add_coordinate_row(list, strings::kLongitude, s_location.lon_deg, Input::kLongitude);
    add_form_buttons(list);
}

/** Leaves the settings, returning to the screen they were opened from. */
void close_settings() {
    if (s_timer != nullptr) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
    }
    lv_screen_load(s_previous);
    lv_obj_delete_async(s_screen);  // async: we are inside one of its buttons' events
    s_screen = nullptr;
    s_context.on_close();
}

/** Back button: one level up; from the menu it closes. */
void on_back(lv_event_t* /*event*/) {
    switch (s_page) {
        case Page::kMenu:
            close_settings();
            break;
        case Page::kWifi:
        case Page::kLocation:
        case Page::kDisplay:
            show_page(Page::kMenu);
            break;
        case Page::kTime:
            show_page(Page::kDisplay);
            break;
        case Page::kUpdate:
            if (s_context.updater->status().state != UpdateState::kReceiving) {  // don't cut an upload off
                s_context.updater->stop();
                show_page(Page::kMenu);
            }
            break;
        case Page::kScan:  // to the form when renaming, to the list when adding
            show_page(s_new ? Page::kWifi : Page::kNetworkForm);
            break;
        case Page::kNetworkForm:
            show_page(Page::kWifi);
            break;
        case Page::kLocationForm:
            show_page(Page::kLocation);
            break;
        case Page::kPickUsual:
            show_page(Page::kNetworkForm);
            break;
        case Page::kKeyboard:
            leave_keyboard();
            break;
    }
}

/** A menu row: opens its page. */
void on_menu_row(lv_event_t* event) {
    const Page page = static_cast<Page>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
    if (page == Page::kUpdate) {
        s_context.updater->start();  // serving only while the page is open
    }
    show_page(page);
}

/**
 * @brief Records a picked name ("" for the automatic choice).
 *
 * @param field  UserPrefs::network or ::location.
 * @param name   Name picked.
 */
void set_choice(char (&field)[settings_cfg::kNameSize], const char* name) {
    strncpy(field, name, sizeof(field) - 1);
    field[sizeof(field) - 1] = '\0';
}

/** A Wi-Fi row: -1 is Auto, otherwise a saved network. */
void on_network_row(lv_event_t* event) {
    const intptr_t i = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    set_choice(s_context.prefs->network, i < 0 ? "" : s_view.lists.networks[i].name);
    show_page(Page::kWifi);  // redraw so the tick moves
}

/** A Location row: -1 is Match Wi-Fi, otherwise a saved location. */
void on_location_row(lv_event_t* event) {
    const intptr_t i = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    set_choice(s_context.prefs->location, i < 0 ? "" : s_view.lists.locations[i].name);
    show_page(Page::kLocation);
}

/** A minus or plus button. The data is the field times 2, plus 1 for plus. */
void on_step(lv_event_t* event) {
    const intptr_t data = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    const int direction = (data % 2 == 1) ? 1 : -1;
    UserPrefs& prefs = *s_context.prefs;
    switch (static_cast<Field>(data / 2)) {
        case Field::kRadius:
            prefs.radius_km = step_radius_km(prefs.radius_km, direction, prefs.miles);
            break;
        case Field::kCardTime:
            prefs.card_seconds = step_card_seconds(prefs.card_seconds, direction);
            break;
        case Field::kBrightness:
            prefs.brightness_pct = step_brightness_pct(prefs.brightness_pct, direction);
            s_context.on_brightness(prefs.brightness_pct);
            break;
        case Field::kUnits:
            prefs.miles = direction > 0;
            prefs.radius_km = snap_radius_km(prefs.radius_km, prefs.miles);  // a round number in the new unit
            break;
    }
    show_page(Page::kDisplay);
}

/**
 * @brief Adds a Display row: title, minus, value, plus.
 *
 * @param list   The page's list.
 * @param title  What is being set.
 * @param value  Its value as text.
 * @param field  Which setting the buttons change.
 */
void add_stepper(lv_obj_t* list, const char* title, const char* value, Field field) {
    lv_obj_t* row = lv_obj_create(list);
    style_tile(row);
    lv_obj_set_size(row, lv_pct(100), metrics().row_height);
    lv_obj_t* label = add_text(row, title, theme::kText);
    lv_obj_set_flex_grow(label, 1);
    const intptr_t base = static_cast<intptr_t>(field) * 2;
    add_small_button(row, strings::kMinus, on_step, base);
    lv_obj_t* shown = add_text(row, value, theme::kAccent);
    lv_obj_set_width(shown, metrics().value_width);
    lv_obj_set_style_text_align(shown, LV_TEXT_ALIGN_CENTER, 0);
    add_small_button(row, strings::kPlus, on_step, base + 1);
}

/**
 * @brief Restore asks to be tapped twice, then brings back the preloaded lists, with the
 *        network and location choices back on automatic. Display settings are kept.
 */
void on_restore(lv_event_t* /*event*/) {
    if (s_confirm_restore) {
        memcpy(s_context.book, s_context.defaults, sizeof(AddressBook));  // byte for byte: see the app
        memset(s_context.prefs->network, 0, sizeof(s_context.prefs->network));
        memset(s_context.prefs->location, 0, sizeof(s_context.prefs->location));
        *s_context.book_changed = true;
    }
    s_confirm_restore = !s_confirm_restore;
    show_page(Page::kMenu);
}

/** Fills the menu, each row noting the current choice. */
void build_menu(lv_obj_t* list) {
    const UserPrefs& prefs = *s_context.prefs;
    add_row(list, strings::kWifi, prefs.network[0] != '\0' ? prefs.network : strings::kAuto, on_menu_row,
            static_cast<intptr_t>(Page::kWifi));
    add_row(list, strings::kLocation, prefs.location[0] != '\0' ? prefs.location : strings::kMatchWifi, on_menu_row,
            static_cast<intptr_t>(Page::kLocation));
    add_row(list, strings::kDisplay, LV_SYMBOL_RIGHT, on_menu_row, static_cast<intptr_t>(Page::kDisplay));
    if (s_context.updater != nullptr) {
        add_row(list, strings::kUpdate, LV_SYMBOL_RIGHT, on_menu_row, static_cast<intptr_t>(Page::kUpdate));
    }
    if (s_context.defaults != nullptr) {
        add_row(list, s_confirm_restore ? strings::kRestoreAgain : strings::kRestore, LV_SYMBOL_REFRESH,
                on_restore, 0);
    }
}

/** Fills the Wi-Fi page. */
void build_wifi(lv_obj_t* list) {
    const SavedLists& lists = s_view.lists;
    const int chosen = network_index(lists, *s_context.prefs);
    add_row(list, strings::kAuto, chosen < 0 ? LV_SYMBOL_OK : nullptr, on_network_row, -1);
    // After an edit that isn't applied yet, the source's positions may not match this list.
    const FlightSource* source = *s_context.book_changed ? nullptr : s_context.source;
    for (size_t i = 0; i < lists.network_count; ++i) {
        const int index = static_cast<int>(i);
        const char* status = nullptr;
        uint32_t color = theme::kMuted;
        if (source != nullptr && source->link_state() == LinkState::kUp && source->connected_network() == index) {
            status = strings::kConnected;
            color = theme::kAccent;
        } else if (source != nullptr && source->network_failed(index)) {
            status = strings::kJoinFailed;
            color = theme::kDoubtful;
        }
        add_entry_row(list, lists.networks[i].name, chosen == index, on_network_row, on_edit_network,
                      static_cast<intptr_t>(i), status, color);
    }
    add_row(list, strings::kAddNetwork, nullptr, on_add_network, 0);
}

/** Fills the Location page. */
void build_location(lv_obj_t* list) {
    const SavedLists& lists = s_view.lists;
    const char* chosen = s_context.prefs->location;
    bool found = false;
    for (size_t i = 0; i < lists.location_count; ++i) {
        found = found || strcmp(lists.locations[i].name, chosen) == 0;
    }
    add_row(list, strings::kMatchWifi, found ? nullptr : LV_SYMBOL_OK, on_location_row, -1);
    for (size_t i = 0; i < lists.location_count; ++i) {
        const char* name = lists.locations[i].name;
        add_entry_row(list, name, strcmp(name, chosen) == 0, on_location_row, on_edit_location,
                      static_cast<intptr_t>(i));
    }
    add_row(list, strings::kAddLocation, nullptr, on_add_location, 0);
}

/**
 * @brief Writes a time as a viewer reads it.
 *
 * @param minute  Minutes after midnight, or quiet::kNever.
 * @param out     Where to write.
 * @param size    Room there.
 */
void format_time(uint16_t minute, char* out, size_t size) {
    if (minute >= quiet::kNever) {
        snprintf(out, size, "%s", strings::kNever);
        return;
    }
    const int hour = minute / 60;
    const int of_twelve = hour % 12 == 0 ? 12 : hour % 12;
    snprintf(out, size, strings::kTimeFmt, of_twelve, minute % 60, hour < 12 ? strings::kAm : strings::kPm);
}

/** @return The time the time page is setting. */
uint16_t& edited_time() {
    return s_setting_off ? s_context.prefs->screen_off_minute : s_context.prefs->screen_on_minute;
}

/** Writes the edited time into the time page's three texts, without rebuilding the page. */
void show_time() {
    const uint16_t minute = edited_time();
    if (minute >= quiet::kNever) {
        for (lv_obj_t* value : s_time_values) {
            lv_label_set_text(value, "-");
        }
        return;
    }
    const int hour = minute / 60;
    lv_label_set_text_fmt(s_time_values[0], "%d", hour % 12 == 0 ? 12 : hour % 12);
    lv_label_set_text_fmt(s_time_values[1], "%02d", minute % 60);
    lv_label_set_text(s_time_values[2], hour < 12 ? strings::kAm : strings::kPm);
}

/**
 * A minus or plus on the time page. The data is the part times 2, plus 1 for plus. Each part
 * wraps on its own, and the page is not rebuilt, so a held button keeps repeating.
 */
void on_time_step(lv_event_t* event) {
    const intptr_t data = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    const int direction = (data % 2 == 1) ? 1 : -1;
    uint16_t& time = edited_time();
    if (time >= quiet::kNever) {
        time = quiet::kDefaultOffMinute;  // the first press only gives Never a time to work from
    } else {
        int hour = time / 60;
        int minute = time % 60;
        switch (static_cast<TimePart>(data / 2)) {
            case TimePart::kHour:  // round the clock face; AM or PM stays
                hour = hour / 12 * 12 + (hour % 12 + 12 + direction) % 12;
                break;
            case TimePart::kMinute:
                minute = (minute + 60 + direction) % 60;
                break;
            case TimePart::kAmPm:
                hour = (hour + 12) % 24;
                break;
        }
        time = static_cast<uint16_t>(hour * 60 + minute);
    }
    show_time();
}

/** The Never row. */
void on_never(lv_event_t* /*event*/) {
    edited_time() = quiet::kNever;
    show_page(Page::kTime);
}

/** A screen time on the Display page. The data is 1 for the off time. */
void on_time_row(lv_event_t* event) {
    s_setting_off = lv_event_get_user_data(event) != nullptr;
    show_page(Page::kTime);
}

/**
 * @brief Adds one part of the time: title, minus, value, plus.
 *
 * @param list   The page's list.
 * @param title  Hour, Minute or AM / PM.
 * @param part   Which it changes.
 */
void add_time_row(lv_obj_t* list, const char* title, TimePart part) {
    lv_obj_t* row = lv_obj_create(list);
    style_tile(row);
    lv_obj_set_size(row, lv_pct(100), metrics().row_height);
    lv_obj_set_flex_grow(add_text(row, title, theme::kText), 1);
    const intptr_t base = static_cast<intptr_t>(part) * 2;
    for (int plus = 0; plus < 2; ++plus) {
        lv_obj_t* button = add_small_button(row, plus ? strings::kPlus : strings::kMinus, nullptr, 0);
        void* data = reinterpret_cast<void*>(base + plus);
        // A tap, or held down to run through the values.
        lv_obj_add_event_cb(button, on_time_step, LV_EVENT_SHORT_CLICKED, data);
        lv_obj_add_event_cb(button, on_time_step, LV_EVENT_LONG_PRESSED_REPEAT, data);
        if (plus == 0) {
            lv_obj_t* value = add_text(row, "", theme::kAccent);
            lv_obj_set_width(value, metrics().value_width);
            lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, 0);
            s_time_values[static_cast<int>(part)] = value;
        }
    }
}

/** Fills the time page. Only the off time can be Never. */
void build_time(lv_obj_t* list) {
    add_time_row(list, strings::kHour, TimePart::kHour);
    add_time_row(list, strings::kMinute, TimePart::kMinute);
    add_time_row(list, strings::kAmPm, TimePart::kAmPm);
    if (s_setting_off) {
        add_row(list, strings::kNever, edited_time() >= quiet::kNever ? LV_SYMBOL_OK : nullptr, on_never, 0);
    }
    show_time();
}

/** Writes the time now at the foot of a time page; also its timer's callback. */
void show_clock(lv_timer_t* /*timer*/) {
    char text[kValueSize];
    uint32_t utc = 0;
    if (hal_get_utc_time(&utc)) {
        const LocalTime now = eastern_time(utc);
        format_time(static_cast<uint16_t>(now.hour * 60 + now.minute), text, sizeof(text));
    } else {
        snprintf(text, sizeof(text), "%s", strings::kTimeUnknown);
    }
    lv_label_set_text_fmt(s_clock, strings::kTimeNowFmt, text);
}

/** Writes the updater's state into the Update page; also its timer's callback. */
void show_update(lv_timer_t* /*timer*/) {
    const UpdateStatus status = s_context.updater->status();
    const bool reachable = status.state != UpdateState::kNoNetwork;
    if (reachable) {
        lv_label_set_text_fmt(s_update_texts[0], strings::kUpdateAddressFmt, status.address);
    } else {
        lv_label_set_text(s_update_texts[0], strings::kUpdateNoNetwork);
    }
    lv_label_set_text(s_update_texts[1], status.code);
    switch (status.state) {
        case UpdateState::kNoNetwork:
            lv_label_set_text(s_update_texts[2], "");
            break;
        case UpdateState::kReady:
            lv_label_set_text(s_update_texts[2], strings::kUpdateReady);
            break;
        case UpdateState::kReceiving:
            lv_label_set_text_fmt(s_update_texts[2], strings::kUpdateReceivingFmt,
                                  static_cast<unsigned>(status.received_kb));
            break;
        case UpdateState::kRestarting:
            lv_label_set_text(s_update_texts[2], strings::kUpdateRestarting);
            break;
        case UpdateState::kFailed:
            lv_label_set_text(s_update_texts[2], strings::kUpdateFailed);
            break;
        case UpdateState::kLocked:
            lv_label_set_text(s_update_texts[2], strings::kUpdateLocked);
            break;
    }
    lv_label_set_text_fmt(s_update_texts[3], strings::kUpdateVersionFmt, status.version);
}

/** Fills the Update page: instructions, address, code, progress and version, as plain text. */
void build_update(lv_obj_t* list) {
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    add_text(list, strings::kUpdateOpen, theme::kMuted);
    s_update_texts[0] = add_text(list, "", theme::kAccent);
    add_text(list, strings::kUpdateCode, theme::kMuted);
    s_update_texts[1] = add_text(list, "", theme::kText);
    s_update_texts[2] = add_text(list, "", theme::kText);
    s_update_texts[3] = add_text(list, "", theme::kMuted);
    show_update(nullptr);
    s_timer = lv_timer_create(show_update, kUpdatePollMs, nullptr);  // show_page() deletes it
}

/** Fills the Display page. */
void build_display(lv_obj_t* list) {
    const UserPrefs& prefs = *s_context.prefs;
    char text[kValueSize];
    if (prefs.miles) {
        const unsigned miles = static_cast<unsigned>(prefs.radius_km * units::kMilesPerKm + 0.5);  // nearest
        snprintf(text, sizeof(text), strings::kRadiusMilesFmt, miles);
    } else {
        snprintf(text, sizeof(text), strings::kRadiusKmFmt, static_cast<unsigned>(prefs.radius_km));
    }
    add_stepper(list, strings::kRadius, text, Field::kRadius);
    snprintf(text, sizeof(text), strings::kSecondsFmt, static_cast<unsigned>(prefs.card_seconds));
    add_stepper(list, strings::kCardTime, text, Field::kCardTime);
    snprintf(text, sizeof(text), strings::kPercentFmt, static_cast<unsigned>(prefs.brightness_pct));
    add_stepper(list, strings::kBrightness, text, Field::kBrightness);
    add_stepper(list, strings::kUnits, prefs.miles ? strings::kMiles : strings::kKm, Field::kUnits);
    format_time(prefs.screen_off_minute, text, sizeof(text));
    add_row(list, strings::kScreenOffAt, text, on_time_row, 1);
    format_time(prefs.screen_on_minute, text, sizeof(text));
    add_row(list, strings::kScreenOnAt, text, on_time_row, 0);
}

/**
 * @brief Builds a page on a new screen, shows it, and deletes the page it replaces.
 *
 * @param page  Page to show.
 */
void show_page(Page page) {
    const Metrics& m = metrics();
    if (s_timer != nullptr) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
    }
    book_view(*s_context.book, &s_view);
    // A button that rebuilds its own page must not send the viewer back to the top.
    const bool same_page = page == s_page && s_list != nullptr && lv_obj_is_valid(s_list);
    const int32_t scroll_y = same_page ? lv_obj_get_scroll_y(s_list) : 0;
    const bool back_from_time = page == Page::kDisplay && s_page == Page::kTime;
    if (page == Page::kTime && s_page == Page::kDisplay && s_list != nullptr) {
        s_display_scroll = lv_obj_get_scroll_y(s_list);
    }
    s_list = nullptr;
    s_page = page;
    if (page != Page::kMenu) {
        s_confirm_restore = false;  // the first tap only counts while the menu stays up
    }
    lv_obj_t* screen = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(screen, lv_color_hex(theme::kBackground), 0);
    lv_obj_set_style_pad_all(screen, m.pad, 0);
    lv_obj_set_style_pad_row(screen, m.pad, 0);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* header = lv_obj_create(screen);
    style_tile(header);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_hor(header, 0, 0);
    lv_obj_set_size(header, lv_pct(100), m.row_height - m.pad);
    add_small_button(header, LV_SYMBOL_LEFT, on_back, 0);
    const char* title = strings::kSettings;
    switch (page) {
        case Page::kWifi:
            title = strings::kWifi;
            break;
        case Page::kLocation:
            title = strings::kLocation;
            break;
        case Page::kDisplay:
            title = strings::kDisplay;
            break;
        case Page::kScan:
            title = strings::kChooseNetwork;
            break;
        case Page::kNetworkForm:
            title = s_index < 0 ? strings::kNewNetwork : strings::kEditNetwork;
            break;
        case Page::kLocationForm:
            title = s_index < 0 ? strings::kNewLocation : strings::kEditLocation;
            break;
        case Page::kPickUsual:
            title = strings::kUsualLocation;
            break;
        case Page::kUpdate:
            title = strings::kUpdate;
            break;
        case Page::kTime:
            title = s_setting_off ? strings::kScreenOffAt : strings::kScreenOnAt;
            break;
        case Page::kKeyboard:
            title = input_title();
            break;
        case Page::kMenu:
            break;
    }
    lv_obj_t* heading = add_text(header, title, theme::kText);
    lv_obj_set_flex_grow(heading, 1);

    if (page == Page::kKeyboard) {
        build_keyboard(screen, header);
    } else {
        lv_obj_t* list = lv_obj_create(screen);  // scrolls if the rows don't fit
        s_list = list;
        lv_obj_set_width(list, lv_pct(100));
        lv_obj_set_flex_grow(list, 1);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 0, 0);
        lv_obj_set_style_pad_row(list, m.pad, 0);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        switch (page) {
            case Page::kMenu:
                build_menu(list);
                break;
            case Page::kWifi:
                build_wifi(list);
                break;
            case Page::kLocation:
                build_location(list);
                break;
            case Page::kDisplay:
                build_display(list);
                break;
            case Page::kScan:
                build_scan(list);
                if (s_scanning) {
                    s_timer = lv_timer_create(on_scan_poll, kScanPollMs, nullptr);
                }
                break;
            case Page::kNetworkForm:
                build_network_form(list);
                break;
            case Page::kLocationForm:
                build_location_form(list);
                break;
            case Page::kPickUsual:
                build_usual(list);
                break;
            case Page::kTime:
                build_time(list);
                break;
            case Page::kUpdate:
                build_update(list);
                break;
            case Page::kKeyboard:
                break;
        }
    }

    if (page == Page::kTime) {  // below the rows: the clock the screen times go by
        s_clock = add_text(screen, "", theme::kMuted);
        lv_obj_set_width(s_clock, lv_pct(100));
        lv_obj_set_style_text_align(s_clock, LV_TEXT_ALIGN_CENTER, 0);
        show_clock(nullptr);
        s_timer = lv_timer_create(show_clock, kClockPollMs, nullptr);  // show_page() deletes it
    }

    if ((same_page || back_from_time) && s_list != nullptr) {
        lv_obj_update_layout(screen);  // the rows need their places before they can be scrolled
        lv_obj_scroll_to_y(s_list, back_from_time ? s_display_scroll : scroll_y, LV_ANIM_OFF);
    }

    lv_screen_load(screen);
    if (s_screen != nullptr) {
        lv_obj_delete_async(s_screen);  // async: we may be inside one of its buttons' events
    }
    s_screen = screen;
}

}  // namespace

/** See settings_screen.h. */
void settings_screen_open(const SettingsContext& context) {
    if (s_screen != nullptr) {
        return;  // already open
    }
    s_context = context;
    s_confirm_restore = false;
    s_previous = lv_screen_active();
    show_page(Page::kMenu);
}

/** See settings_screen.h. */
bool settings_screen_is_updating() { return s_screen != nullptr && s_page == Page::kUpdate; }

/** See settings_screen.h. */
bool settings_screen_is_open() { return s_screen != nullptr; }

/** See settings_screen.h. */
void settings_screen_reset() {
    s_screen = nullptr;
    s_timer = nullptr;
    s_list = nullptr;
}
