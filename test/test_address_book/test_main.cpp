// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the address book: adding, editing and removing saved networks and
 *        locations, keeping references right, and saving.
 */
#include <unity.h>

#include <cmath>    // NAN
#include <cstring>  // strcpy, memset

#include "app/address_book.h"
#include "platform/fake/fake_settings_store.h"

static AddressBook g_book;
static UserPrefs g_prefs;

static NetworkEntry network(const char* name, const char* password, const char* location) {
    NetworkEntry e{};
    strcpy(e.name, name);
    strcpy(e.password, password);
    strcpy(e.location, location);
    return e;
}

static LocationEntry location(const char* name, double lat, double lon) {
    LocationEntry e{};
    strcpy(e.name, name);
    e.lat_deg = lat;
    e.lon_deg = lon;
    return e;
}

void setUp() {
    g_book = book_empty();
    g_prefs = prefs_defaults();
    book_put_location(g_book, -1, location("Home", 1, 2), g_prefs);
    book_put_location(g_book, -1, location("Office", 3, 4), g_prefs);
    book_put_network(g_book, -1, network("HomeNet", "password1", "Home"), g_prefs);
}
void tearDown() {}

/** Entries are added in order. */
void test_add() {
    TEST_ASSERT_EQUAL_UINT8(2, g_book.location_count);
    TEST_ASSERT_EQUAL_UINT8(1, g_book.network_count);
    TEST_ASSERT_EQUAL_STRING("Office", g_book.locations[1].name);
    TEST_ASSERT_EQUAL_STRING("password1", g_book.networks[0].password);
}

/** Names must be there and unique; a password is empty (open network) or 8 or more. */
void test_network_rules() {
    TEST_ASSERT_TRUE(BookError::kNoName == book_put_network(g_book, -1, network("", "", ""), g_prefs));
    TEST_ASSERT_TRUE(BookError::kNameTaken == book_put_network(g_book, -1, network("HomeNet", "", ""), g_prefs));
    TEST_ASSERT_TRUE(BookError::kShortPassword == book_put_network(g_book, -1, network("Cafe", "1234567", ""), g_prefs));
    TEST_ASSERT_TRUE(BookError::kOk == book_put_network(g_book, -1, network("Cafe", "", ""), g_prefs));
    TEST_ASSERT_TRUE(BookError::kOk == book_put_network(g_book, 0, network("HomeNet", "password2", "Home"), g_prefs));
}

/** Coordinates must be on the globe, and given. */
void test_location_rules() {
    TEST_ASSERT_TRUE(BookError::kBadLatitude == book_put_location(g_book, -1, location("X", 90.1, 0), g_prefs));
    TEST_ASSERT_TRUE(BookError::kBadLatitude == book_put_location(g_book, -1, location("X", NAN, 0), g_prefs));
    TEST_ASSERT_TRUE(BookError::kBadLongitude == book_put_location(g_book, -1, location("X", 0, -180.5), g_prefs));
    TEST_ASSERT_TRUE(BookError::kNameTaken == book_put_location(g_book, -1, location("Home", 0, 0), g_prefs));
}

/** The book has a fixed size. */
void test_full() {
    char name[] = "L0";
    while (g_book.location_count < book_cfg::kMaxLocations) {
        ++name[1];
        TEST_ASSERT_TRUE(BookError::kOk == book_put_location(g_book, -1, location(name, 0, 0), g_prefs));
    }
    TEST_ASSERT_TRUE(BookError::kFull == book_put_location(g_book, -1, location("Extra", 0, 0), g_prefs));
}

/** Renaming carries the new name to networks and choices that used the old one. */
void test_rename_follows_references() {
    strcpy(g_prefs.location, "Home");
    strcpy(g_prefs.network, "HomeNet");

    book_put_location(g_book, 0, location("House", 1, 2), g_prefs);
    book_put_network(g_book, 0, network("NewNet", "password1", "House"), g_prefs);

    TEST_ASSERT_EQUAL_STRING("House", g_prefs.location);
    TEST_ASSERT_EQUAL_STRING("NewNet", g_prefs.network);
    TEST_ASSERT_EQUAL_STRING("House", g_book.networks[0].location);
}

/** Removing clears what pointed at the entry; the last location stays. */
void test_remove() {
    strcpy(g_prefs.location, "Home");
    strcpy(g_prefs.network, "HomeNet");

    TEST_ASSERT_TRUE(BookError::kOk == book_remove_location(g_book, 0, g_prefs));
    TEST_ASSERT_EQUAL_STRING("", g_prefs.location);
    TEST_ASSERT_EQUAL_STRING("", g_book.networks[0].location);
    TEST_ASSERT_EQUAL_STRING("Office", g_book.locations[0].name);
    TEST_ASSERT_TRUE(BookError::kLastLocation == book_remove_location(g_book, 0, g_prefs));

    book_remove_network(g_book, 0, g_prefs);
    TEST_ASSERT_EQUAL_UINT8(0, g_book.network_count);
    TEST_ASSERT_EQUAL_STRING("", g_prefs.network);
}

/** The view lists the same names and positions. */
void test_view() {
    BookView view;
    book_view(g_book, &view);

    TEST_ASSERT_EQUAL_size_t(1, view.lists.network_count);
    TEST_ASSERT_EQUAL_STRING("HomeNet", view.lists.networks[0].name);
    TEST_ASSERT_EQUAL_STRING("Home", view.lists.networks[0].usual_location);
    TEST_ASSERT_EQUAL_size_t(2, view.lists.location_count);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, static_cast<float>(view.lists.locations[1].position.lat_deg));
}

/** A saved book comes back; nothing saved or a broken block does not load. */
void test_save_and_load() {
    FakeSettingsStore store;
    AddressBook back = book_empty();
    TEST_ASSERT_FALSE(book_load(store, &back));

    book_save(store, g_book);
    TEST_ASSERT_TRUE(book_load(store, &back));
    TEST_ASSERT_EQUAL_STRING("HomeNet", back.networks[0].name);

    AddressBook broken = g_book;
    broken.location_count = 200;
    book_save(store, broken);
    TEST_ASSERT_FALSE(book_load(store, &back));
}

/** A forgotten book no longer loads, so the preloaded entries are used again. */
void test_forget() {
    FakeSettingsStore store;
    book_save(store, g_book);

    book_forget(store);

    AddressBook back = book_empty();
    TEST_ASSERT_FALSE(book_load(store, &back));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests.
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_add);
    RUN_TEST(test_network_rules);
    RUN_TEST(test_location_rules);
    RUN_TEST(test_full);
    RUN_TEST(test_rename_follows_references);
    RUN_TEST(test_remove);
    RUN_TEST(test_view);
    RUN_TEST(test_save_and_load);
    RUN_TEST(test_forget);
    return UNITY_END();
}
