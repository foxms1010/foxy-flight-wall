// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file settings_screen.h
 * @brief The settings screens: a menu, the Wi-Fi, Location and Display pages, and the pages
 *        that add and edit saved networks and locations with an on-screen keyboard.
 *
 * Each page is its own LVGL screen, built when opened and deleted when left, to save memory.
 * The screens change the UserPrefs and AddressBook they are given; the app applies and saves
 * them on close. An entry being edited is a draft until Save is tapped.
 * Brightness is the exception: it is applied as it changes, so it can be judged.
 */
#pragma once

#include <cstdint>  // uint8_t

#include "app/address_book.h"
#include "app/firmware_updater.h"
#include "app/flight_source.h"
#include "app/network_scanner.h"
#include "app/settings.h"

/** What the screens work on. The pointers must stay valid until the screens close. */
struct SettingsContext {
    AddressBook* book;                       ///< Saved networks and locations.
    UserPrefs* prefs;                        ///< Changed by the screens.
    bool* book_changed;                      ///< Set true when the book is changed.
    NetworkScanner* scanner;                 ///< Finds networks, or nullptr to type names only.
    void (*on_brightness)(uint8_t percent);  ///< Called when brightness changes.
    void (*on_close)();                      ///< Called after the last page has been left.
    const AddressBook* defaults;             ///< Preloaded entries the menu can restore, or nullptr.
    const FlightSource* source;              ///< Says which network is connected, or nullptr.
    FirmwareUpdater* updater;                ///< Updates over Wi-Fi, or nullptr if this board cannot.
};

/**
 * @brief Shows the settings menu over the current screen.
 *
 * @param context  What to edit, and who to tell.
 */
void settings_screen_open(const SettingsContext& context);

/** @return Whether the Update page is open. */
bool settings_screen_is_updating();

/** @return True while any settings page is showing. */
bool settings_screen_is_open();

/**
 * @brief Forgets any open page without touching LVGL. Call after LVGL has been restarted.
 */
void settings_screen_reset();
