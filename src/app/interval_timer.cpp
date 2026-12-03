// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file interval_timer.cpp
 * @brief Repeating-interval check. See interval_timer.h.
 */
#include "app/interval_timer.h"

/**
 * @brief Starts the timer at @p now_ms. See interval_timer.h.
 */
void interval_timer_reset(IntervalTimer& t, uint32_t interval_ms, uint32_t now_ms) {
    t.interval_ms = interval_ms;
    t.last_ms = now_ms;
}

/**
 * @brief Fires once per interval and restarts. See interval_timer.h.
 *
 * `now_ms - last_ms` is unsigned subtraction, which gives the right elapsed time even when
 * the clock has wrapped past 0 in between. Restarting from @p now_ms (not from the old
 * deadline) is what makes a late check fire once instead of repeatedly catching up.
 */
bool interval_timer_due(IntervalTimer& t, uint32_t now_ms) {
    const uint32_t elapsed = now_ms - t.last_ms;
    if (elapsed < t.interval_ms) {
        return false;
    }
    t.last_ms = now_ms;
    return true;
}
