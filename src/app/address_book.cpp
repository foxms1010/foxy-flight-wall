// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file address_book.cpp
 * @brief Saved networks and locations. See address_book.h.
 */
#include "app/address_book.h"

#include <cstring>  // strcmp, strlen, strncpy, memset

namespace {

constexpr double kMaxLatitude = 90.0;    ///< Degrees either side of the equator.
constexpr double kMaxLongitude = 180.0;  ///< Degrees either side of Greenwich.

/**
 * @brief Whether another entry already has a name.
 *
 * @param entries  Entries to search.
 * @param count    How many.
 * @param name     Name wanted.
 * @param except   Entry being replaced, or -1.
 * @return True if taken.
 */
template <typename Entry>
bool name_taken(const Entry* entries, size_t count, const char* name, int except) {
    for (size_t i = 0; i < count; ++i) {
        if (static_cast<int>(i) != except && strcmp(entries[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Points every reference to a location name at another name ("" for none).
 *
 * @param book   Its networks' usual locations are updated.
 * @param prefs  So is the chosen location.
 * @param from   Old name.
 * @param to     New name.
 */
void rename_references(AddressBook& book, UserPrefs& prefs, const char* from, const char* to) {
    for (size_t i = 0; i < book.network_count; ++i) {
        if (strcmp(book.networks[i].location, from) == 0) {
            strncpy(book.networks[i].location, to, sizeof(book.networks[i].location) - 1);
        }
    }
    if (strcmp(prefs.location, from) == 0) {
        strncpy(prefs.location, to, sizeof(prefs.location) - 1);
    }
}

/** Removes entry @p index, moving the rest up and clearing the freed one. */
template <typename Entry>
void erase(Entry* entries, uint8_t& count, size_t index) {
    for (size_t i = index; i + 1 < count; ++i) {
        entries[i] = entries[i + 1];
    }
    entries[--count] = Entry{};
}

/** Whether a fixed-size text field has its terminating '\0'. */
template <size_t N>
bool terminated(const char (&text)[N]) {
    return memchr(text, '\0', N) != nullptr;
}

}  // namespace

AddressBook book_empty() {
    AddressBook book{};
    book.version = book_cfg::kVersion;
    return book;
}

BookError book_put_network(AddressBook& book, int index, const NetworkEntry& entry, UserPrefs& prefs) {
    if (entry.name[0] == '\0') {
        return BookError::kNoName;
    }
    if (name_taken(book.networks, book.network_count, entry.name, index)) {
        return BookError::kNameTaken;
    }
    const size_t length = strlen(entry.password);
    if (length > 0 && length < book_cfg::kMinPasswordLength) {
        return BookError::kShortPassword;
    }
    if (index < 0 || index >= book.network_count) {
        if (book.network_count >= book_cfg::kMaxNetworks) {
            return BookError::kFull;
        }
        index = book.network_count++;
    } else if (strcmp(prefs.network, book.networks[index].name) == 0) {
        strncpy(prefs.network, entry.name, sizeof(prefs.network) - 1);
    }
    book.networks[index] = entry;
    return BookError::kOk;
}

BookError book_put_location(AddressBook& book, int index, const LocationEntry& entry, UserPrefs& prefs) {
    if (entry.name[0] == '\0') {
        return BookError::kNoName;
    }
    if (name_taken(book.locations, book.location_count, entry.name, index)) {
        return BookError::kNameTaken;
    }
    // Written so that NaN ("not given") is refused too.
    if (!(entry.lat_deg >= -kMaxLatitude && entry.lat_deg <= kMaxLatitude)) {
        return BookError::kBadLatitude;
    }
    if (!(entry.lon_deg >= -kMaxLongitude && entry.lon_deg <= kMaxLongitude)) {
        return BookError::kBadLongitude;
    }
    if (index < 0 || index >= book.location_count) {
        if (book.location_count >= book_cfg::kMaxLocations) {
            return BookError::kFull;
        }
        index = book.location_count++;
    } else {
        rename_references(book, prefs, book.locations[index].name, entry.name);
    }
    book.locations[index] = entry;
    return BookError::kOk;
}

void book_remove_network(AddressBook& book, size_t index, UserPrefs& prefs) {
    if (index >= book.network_count) {
        return;
    }
    if (strcmp(prefs.network, book.networks[index].name) == 0) {
        memset(prefs.network, 0, sizeof(prefs.network));
    }
    erase(book.networks, book.network_count, index);
}

BookError book_remove_location(AddressBook& book, size_t index, UserPrefs& prefs) {
    if (book.location_count <= 1 || index >= book.location_count) {
        return BookError::kLastLocation;
    }
    rename_references(book, prefs, book.locations[index].name, "");
    erase(book.locations, book.location_count, index);
    return BookError::kOk;
}

bool book_load(SettingsStore& store, AddressBook* book) {
    AddressBook saved{};
    if (!store.load(&saved, sizeof(saved)) || saved.version != book_cfg::kVersion) {
        return false;
    }
    if (saved.network_count > book_cfg::kMaxNetworks || saved.location_count < 1 ||
        saved.location_count > book_cfg::kMaxLocations) {
        return false;
    }
    for (const NetworkEntry& e : saved.networks) {
        if (!terminated(e.name) || !terminated(e.password) || !terminated(e.location)) {
            return false;
        }
    }
    for (const LocationEntry& e : saved.locations) {
        if (!terminated(e.name)) {
            return false;
        }
    }
    *book = saved;
    return true;
}

void book_save(SettingsStore& store, const AddressBook& book) { store.save(&book, sizeof(book)); }

void book_forget(SettingsStore& store) {
    const AddressBook none{};  // version 0 and no locations: book_load() refuses it
    store.save(&none, sizeof(none));
}

void book_view(const AddressBook& book, BookView* view) {
    for (size_t i = 0; i < book.network_count; ++i) {
        view->networks[i] = NetworkInfo{book.networks[i].name, book.networks[i].location};
    }
    for (size_t i = 0; i < book.location_count; ++i) {
        view->locations[i] = SavedLocation{book.locations[i].name,
                                           {book.locations[i].lat_deg, book.locations[i].lon_deg}};
    }
    view->lists = SavedLists{view->networks, book.network_count, view->locations, book.location_count};
}
