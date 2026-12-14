// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file test_main.cpp
 * @brief Unity tests for the settings model: defaults, saving, stepping values, and which
 *        location is in use.
 */
#include <unity.h>

#include <cstring>  // strcpy

#include "app/settings.h"
#include "platform/fake/fake_settings_store.h"

static const NetworkInfo kNetworks[] = {{"HomeNet", "Home"}, {"WorkNet", "Office"}, {"Cafe", nullptr}};
static const SavedLocation kLocations[] = {{"Home", {1.0, 2.0}}, {"Office", {3.0, 4.0}}, {"Airport", {5.0, 6.0}}};
static const SavedLists kLists{kNetworks, 3, kLocations, 3};

static FakeSettingsStore g_store;

void setUp() { g_store = FakeSettingsStore{}; }
void tearDown() {}

/**
 * @brief A new board starts on Auto and Match Wi-Fi, 10 km, 3 s, full brightness, km.
 */
void test_defaults() {
    const UserPrefs p = prefs_defaults();

    TEST_ASSERT_EQUAL_STRING("", p.network);
    TEST_ASSERT_EQUAL_STRING("", p.location);
    TEST_ASSERT_EQUAL_UINT8(10, p.radius_km);
    TEST_ASSERT_EQUAL_UINT8(3, p.card_seconds);
    TEST_ASSERT_EQUAL_UINT8(100, p.brightness_pct);
    TEST_ASSERT_FALSE(p.miles);
}

/**
 * @brief What is saved comes back.
 */
void test_save_then_load() {
    UserPrefs p = prefs_defaults();
    strcpy(p.location, "Office");
    p.radius_km = 30;
    p.miles = true;

    prefs_save(g_store, p);
    const UserPrefs back = prefs_load(g_store);

    TEST_ASSERT_EQUAL_STRING("Office", back.location);
    TEST_ASSERT_EQUAL_UINT8(30, back.radius_km);
    TEST_ASSERT_TRUE(back.miles);
}

/**
 * @brief Nothing saved, another version, or nonsense values all give usable settings.
 */
void test_bad_saved_data_gives_safe_values() {
    TEST_ASSERT_EQUAL_UINT8(10, prefs_load(g_store).radius_km);

    UserPrefs p = prefs_defaults();
    p.version = 99;
    p.radius_km = 50;
    prefs_save(g_store, p);
    TEST_ASSERT_EQUAL_UINT8(10, prefs_load(g_store).radius_km);

    p = prefs_defaults();
    p.radius_km = 0;
    p.card_seconds = 0;
    p.brightness_pct = 0;
    memset(p.location, 'x', sizeof(p.location));  // not terminated
    prefs_save(g_store, p);
    const UserPrefs back = prefs_load(g_store);
    TEST_ASSERT_EQUAL_UINT8(10, back.radius_km);
    TEST_ASSERT_EQUAL_UINT8(3, back.card_seconds);
    TEST_ASSERT_EQUAL_UINT8(100, back.brightness_pct);
    TEST_ASSERT_TRUE(strlen(back.location) < sizeof(back.location));
}

/**
 * @brief + and - walk fixed steps and stop at the ends. Brightness never reaches zero.
 */
void test_stepping() {
    TEST_ASSERT_EQUAL_UINT8(15, step_radius_km(10, +1));
    TEST_ASSERT_EQUAL_UINT8(5, step_radius_km(10, -1));
    TEST_ASSERT_EQUAL_UINT8(5, step_radius_km(5, -1));
    TEST_ASSERT_EQUAL_UINT8(50, step_radius_km(50, +1));
    TEST_ASSERT_EQUAL_UINT8(5, step_card_seconds(3, +1));
    TEST_ASSERT_EQUAL_UINT8(3, step_card_seconds(3, -1));
    TEST_ASSERT_EQUAL_UINT8(80, step_brightness_pct(100, -1));
    TEST_ASSERT_EQUAL_UINT8(20, step_brightness_pct(20, -1));
    TEST_ASSERT_EQUAL_UINT8(100, step_brightness_pct(100, +1));
}

/**
 * @brief The chosen network is found by name; Auto or a name no longer saved is -1.
 */
void test_network_index() {
    UserPrefs p = prefs_defaults();
    TEST_ASSERT_EQUAL_INT(-1, network_index(kLists, p));
    strcpy(p.network, "WorkNet");
    TEST_ASSERT_EQUAL_INT(1, network_index(kLists, p));
    strcpy(p.network, "Gone");
    TEST_ASSERT_EQUAL_INT(-1, network_index(kLists, p));
}

/**
 * @brief A picked location wins, whatever the network.
 */
void test_picked_location_wins() {
    UserPrefs p = prefs_defaults();
    strcpy(p.location, "Airport");

    TEST_ASSERT_EQUAL_size_t(2, active_location(kLists, p, 1));
}

/**
 * @brief Match Wi-Fi uses the connected network's usual location, then the chosen
 *        network's, then the first location.
 */
void test_match_wifi() {
    UserPrefs p = prefs_defaults();
    TEST_ASSERT_EQUAL_size_t(1, active_location(kLists, p, 1));
    TEST_ASSERT_EQUAL_size_t(0, active_location(kLists, p, -1));
    TEST_ASSERT_EQUAL_size_t(0, active_location(kLists, p, 2));  // no usual location
    strcpy(p.network, "WorkNet");
    TEST_ASSERT_EQUAL_size_t(1, active_location(kLists, p, -1));
    strcpy(p.location, "Gone");  // removed from the lists: behaves as Match Wi-Fi
    TEST_ASSERT_EQUAL_size_t(1, active_location(kLists, p, -1));
}

/**
 * @brief Test runner entry point.
 *
 * @return The number of failed tests.
 */
int main() {
    UNITY_BEGIN();
    RUN_TEST(test_defaults);
    RUN_TEST(test_save_then_load);
    RUN_TEST(test_bad_saved_data_gives_safe_values);
    RUN_TEST(test_stepping);
    RUN_TEST(test_network_index);
    RUN_TEST(test_picked_location_wins);
    RUN_TEST(test_match_wifi);
    return UNITY_END();
}
