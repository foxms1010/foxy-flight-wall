// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file carousel.h
 * @brief Decides which card is showing: advances on a timer, or right away on a tap.
 *
 * Pure logic: it takes the current time as a parameter instead of reading a clock, so tests
 * can step through time exactly. It knows nothing about flights or LVGL; it only tracks an
 * index into a list of @c count items.
 */
#pragma once

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

/** State of a rotating list of cards. Set up with carousel_reset() before use. */
struct Carousel {
    size_t count;             ///< Number of cards. 0 means nothing to show.
    size_t index;             ///< Card showing now, in [0, count). 0 when count is 0.
    uint32_t interval_ms;     ///< Time each card stays up before advancing on its own.
    uint32_t last_change_ms;  ///< When the current card appeared.
};

/**
 * @brief Starts (or restarts) the carousel at the first card.
 *
 * @param c            Carousel to set up.
 * @param count        Number of cards.
 * @param interval_ms  How long each card stays up, in ms. Must be greater than 0.
 * @param now_ms       Current time, from the same clock later passed to carousel_update().
 */
void carousel_reset(Carousel& c, size_t count, uint32_t interval_ms, uint32_t now_ms);

/**
 * @brief Advances to the next card if the current one has been up for the full interval.
 *
 * Call often (every loop pass). Wraps from the last card back to the first. With fewer than
 * two cards there's nothing to change to, so it never advances. Safe across the 32-bit clock
 * wrapping to 0 (about every 49.7 days).
 *
 * @param c       Carousel to update.
 * @param now_ms  Current time.
 * @return True if the index changed, so the caller should redraw.
 */
bool carousel_update(Carousel& c, uint32_t now_ms);

/**
 * @brief Advances to the next card now (for example on a tap), and restarts the timer.
 *
 * Restarting the timer means the new card gets its full interval, instead of being replaced
 * moments later by the automatic advance.
 *
 * @param c       Carousel to advance.
 * @param now_ms  Current time.
 * @return True if the index changed (false with fewer than two cards).
 */
bool carousel_next(Carousel& c, uint32_t now_ms);

/**
 * @brief Swaps in a new list of cards without restarting the timer.
 *
 * Used when fresh data arrives: the card on screen keeps its remaining time, instead of the
 * display jumping or the interval starting over. The caller picks which card to show in the
 * new list (for example the same aircraft, which may have moved in the ordering).
 *
 * @param c          Carousel to update.
 * @param new_count  Number of cards in the new list.
 * @param new_index  Card to show. Clamped to the last card; 0 if @p new_count is 0.
 */
void carousel_replace(Carousel& c, size_t new_count, size_t new_index);
