// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file address_book.h
 * @brief The saved Wi-Fi networks and locations, which can be added, edited and removed.
 *
 * Plain data of fixed size, saved as one block. Passwords are stored as they are: on the CYD
 * that is unencrypted flash. Entries refer to locations by name, so renaming and removing
 * here keeps those references, and the viewer's choices, right.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint8_t

#include "app/settings.h"
#include "app/settings_store.h"

/** Sizes and limits of the book. */
namespace book_cfg {

constexpr size_t kMaxNetworks = 5;           ///< Most saved networks.
constexpr size_t kMaxLocations = 6;          ///< Most saved locations.
constexpr size_t kPasswordSize = 64 + 1;     ///< Room for a WPA password.
constexpr size_t kMinPasswordLength = 8;     ///< Shortest WPA password; "" is an open network.
constexpr uint8_t kVersion = 1;              ///< Layout of the saved block.

}  // namespace book_cfg

/** A saved network. */
struct NetworkEntry {
    char name[settings_cfg::kNameSize];      ///< Wi-Fi name.
    char password[book_cfg::kPasswordSize];  ///< "" for an open network.
    char location[settings_cfg::kNameSize];  ///< Usual location's name, or "".
};

/** A saved place. */
struct LocationEntry {
    char name[settings_cfg::kNameSize];  ///< Shown on the card.
    double lat_deg;                      ///< Latitude.
    double lon_deg;                      ///< Longitude.
};

/** Everything saved. */
struct AddressBook {
    uint8_t version;         ///< book_cfg::kVersion.
    uint8_t network_count;   ///< Entries used in networks.
    uint8_t location_count;  ///< Entries used in locations; at least 1 in a usable book.
    NetworkEntry networks[book_cfg::kMaxNetworks];
    LocationEntry locations[book_cfg::kMaxLocations];
};

/** Why an entry was refused. */
enum class BookError {
    kOk,            ///< Done.
    kNoName,        ///< The name is empty.
    kNameTaken,     ///< Another entry has it.
    kShortPassword,  ///< 1 to 7 characters.
    kBadLatitude,   ///< Missing, or not from -90 to 90.
    kBadLongitude,  ///< Missing, or not from -180 to 180.
    kFull,          ///< No room.
    kLastLocation,  ///< One location must remain.
};

/** The book as the pick lists and location rules want it. Points into the book. */
struct BookView {
    NetworkInfo networks[book_cfg::kMaxNetworks];
    SavedLocation locations[book_cfg::kMaxLocations];
    SavedLists lists;
};

/** @return A book with nothing in it. */
AddressBook book_empty();

/**
 * @brief Adds or replaces a network.
 *
 * @param book   Book to change.
 * @param index  Entry to replace, or -1 to add.
 * @param entry  The network.
 * @param prefs  A renamed network stays chosen.
 * @return kOk, or why nothing changed.
 */
BookError book_put_network(AddressBook& book, int index, const NetworkEntry& entry, UserPrefs& prefs);

/** Like book_put_network(), for a location; a new name reaches the entries that used the old. */
BookError book_put_location(AddressBook& book, int index, const LocationEntry& entry, UserPrefs& prefs);

/**
 * @brief Removes a network; if it was chosen, the choice becomes Auto.
 */
void book_remove_network(AddressBook& book, size_t index, UserPrefs& prefs);

/**
 * @brief Removes a location, clearing whatever pointed at it.
 *
 * @return kLastLocation, and no change, if it is the only one.
 */
BookError book_remove_location(AddressBook& book, size_t index, UserPrefs& prefs);

/**
 * @brief Reads a saved book.
 *
 * @param store  Where it was saved.
 * @param book   Receives it when this returns true.
 * @return False if none is saved or what is there is unusable.
 */
bool book_load(SettingsStore& store, AddressBook* book);

/** Saves a book. */
void book_save(SettingsStore& store, const AddressBook& book);

/**
 * @brief Discards the saved book, so the preloaded entries are used again from now on.
 *
 * @param store  Where it was saved.
 */
void book_forget(SettingsStore& store);

/**
 * @brief Lists a book's names and positions.
 *
 * @param book  Must stay unchanged while the view is used (call again after a change).
 * @param view  Receives the lists.
 */
void book_view(const AddressBook& book, BookView* view);
