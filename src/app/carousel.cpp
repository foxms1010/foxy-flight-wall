// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file carousel.cpp
 * @brief Timed and tap-driven card rotation. See carousel.h.
 */
#include "app/carousel.h"

namespace {

/**
 * @brief Moves to the next card (wrapping) and marks it as shown at @p now_ms.
 *
 * @param c       Carousel to advance. Must have at least two cards.
 * @param now_ms  Time the new card appears.
 */
void advance(Carousel& c, uint32_t now_ms) {
    c.index = (c.index + 1) % c.count;  // after the last card, back to 0
    c.last_change_ms = now_ms;
}

}  // namespace

/**
 * @brief Starts at the first card. See carousel.h.
 */
void carousel_reset(Carousel& c, size_t count, uint32_t interval_ms, uint32_t now_ms) {
    c.count = count;
    c.index = 0;
    c.interval_ms = interval_ms;
    c.last_change_ms = now_ms;
}

/**
 * @brief Advances once the interval is up. See carousel.h.
 *
 * `now_ms - last_change_ms` is unsigned subtraction, which gives the right elapsed time even
 * when the clock has wrapped past 0 in between. Comparing raw times (`now_ms >= deadline`)
 * would break at the wrap.
 */
bool carousel_update(Carousel& c, uint32_t now_ms) {
    if (c.count < 2) {
        return false;  // nothing to rotate to
    }
    const uint32_t elapsed = now_ms - c.last_change_ms;
    if (elapsed < c.interval_ms) {
        return false;
    }
    advance(c, now_ms);
    return true;
}

/**
 * @brief Advances immediately and restarts the timer. See carousel.h.
 */
bool carousel_next(Carousel& c, uint32_t now_ms) {
    if (c.count < 2) {
        return false;
    }
    advance(c, now_ms);
    return true;
}

/**
 * @brief Swaps in a new list, keeping the timer. See carousel.h.
 *
 * last_change_ms is deliberately left alone: the card on screen keeps the time it has already
 * been up, so a data refresh neither cuts it short nor makes it last longer.
 */
void carousel_replace(Carousel& c, size_t new_count, size_t new_index) {
    c.count = new_count;
    if (new_count == 0) {
        c.index = 0;
    } else {
        c.index = (new_index < new_count) ? new_index : new_count - 1;  // clamp to the last card
    }
}
