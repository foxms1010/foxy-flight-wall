// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file lookup_cache.h
 * @brief Remembers the answers to lookups by a short text key, so each key is asked about once.
 *
 * A fixed-size table with no heap use. Both answers are kept: a value that was found, and
 * "the service doesn't know this key" (so private and unlisted flights aren't asked about on
 * every refresh). Entries expire, because answers can change (airlines reuse a callsign for
 * different routes on different days).
 *
 * Pure logic: the time is a parameter, and expiry is correct across the 32-bit millisecond
 * clock wrapping to 0. It is a template, so the whole implementation lives in this header.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t
#include <cstring>  // strcmp, strncpy

/** What a cache lookup found. */
enum class CacheResult {
    kMiss,     ///< Nothing remembered (never asked, or the entry expired). Worth looking up.
    kKnown,    ///< A value is remembered; it was copied out.
    kUnknown,  ///< "No such key" is remembered. Don't ask again yet.
};

/**
 * @brief A small, fixed-capacity cache of values by text key.
 *
 * @tparam Value    What is remembered. Plain data that `Value{}` can clear.
 * @tparam KeySize  Longest key, including the terminating '\0'.
 */
template <typename Value, size_t KeySize>
class LookupCache {
public:
    /** Most keys remembered at once. When full, the oldest entry is replaced. */
    static constexpr size_t kCapacity = 32;

    /**
     * @param ttl_ms  How long an entry stays valid, in ms.
     */
    explicit LookupCache(uint32_t ttl_ms) : ttl_ms_(ttl_ms) {}

    /**
     * @brief Looks up a key.
     *
     * `now_ms - stored_ms` is unsigned subtraction, which gives the right age even when the
     * clock has wrapped past 0 in between.
     *
     * @param key     Text key, such as a callsign.
     * @param now_ms  Current time.
     * @param value   Receives the value when the result is kKnown; cleared otherwise.
     * @return kKnown, kUnknown, or kMiss (including when the entry has expired).
     */
    CacheResult get(const char* key, uint32_t now_ms, Value* value) const {
        *value = Value{};
        for (const Entry& e : entries_) {
            if (e.used && strcmp(e.key, key) == 0) {
                if ((now_ms - e.stored_ms) >= ttl_ms_) {
                    return CacheResult::kMiss;  // expired
                }
                if (!e.known) {
                    return CacheResult::kUnknown;
                }
                *value = e.value;
                return CacheResult::kKnown;
            }
        }
        return CacheResult::kMiss;
    }

    /**
     * @brief Remembers a value. Replaces any earlier entry for the key.
     *
     * @param key     Text key.
     * @param value   The value to remember.
     * @param now_ms  Current time, recorded as when the entry was stored.
     */
    void put_known(const char* key, const Value& value, uint32_t now_ms) { store(key, &value, now_ms); }

    /**
     * @brief Remembers that the key is unknown. Replaces any earlier entry for it.
     *
     * @param key     Text key.
     * @param now_ms  Current time.
     */
    void put_unknown(const char* key, uint32_t now_ms) { store(key, nullptr, now_ms); }

private:
    /** One remembered key. */
    struct Entry {
        bool used;           ///< False for an empty slot.
        bool known;          ///< True: value holds an answer. False: remembered as unknown.
        char key[KeySize];   ///< Key.
        Value value;         ///< The answer, when known.
        uint32_t stored_ms;  ///< When the entry was stored.
    };

    /**
     * @brief Chooses the slot to store @p key in.
     *
     * In order of preference: the slot it already occupies (so there is never a duplicate), an
     * empty slot, or the oldest entry. "Oldest" is the largest `now_ms - stored_ms`, which
     * stays correct when the clock wraps past 0.
     *
     * @param key     Key being stored.
     * @param now_ms  Current time.
     * @return The slot to overwrite.
     */
    Entry& slot_for(const char* key, uint32_t now_ms) {
        for (Entry& e : entries_) {
            if (e.used && strcmp(e.key, key) == 0) {
                return e;
            }
        }
        Entry* oldest = &entries_[0];
        uint32_t oldest_age = 0;
        for (Entry& e : entries_) {
            if (!e.used) {
                return e;  // an empty slot: nothing needs to be evicted
            }
            const uint32_t age = now_ms - e.stored_ms;
            if (age >= oldest_age) {
                oldest = &e;
                oldest_age = age;
            }
        }
        return *oldest;
    }

    /**
     * @brief Writes an entry. A null @p value stores an "unknown" answer.
     *
     * @param key     Key.
     * @param value   The answer, or nullptr to remember "unknown".
     * @param now_ms  Current time.
     */
    void store(const char* key, const Value* value, uint32_t now_ms) {
        Entry& e = slot_for(key, now_ms);
        e.used = true;
        e.known = (value != nullptr);
        strncpy(e.key, key, KeySize - 1);
        e.key[KeySize - 1] = '\0';
        e.value = (value != nullptr) ? *value : Value{};
        e.stored_ms = now_ms;
    }

    uint32_t ttl_ms_;                ///< How long an entry stays valid.
    Entry entries_[kCapacity] = {};  ///< The table.
};
