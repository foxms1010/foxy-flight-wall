// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file interval_timer.h
 * @brief "Has N milliseconds passed?" for things that repeat, such as polling an API.
 *
 * Pure logic: the current time is a parameter, so tests can step to the exact millisecond.
 * Correct across the 32-bit millisecond clock wrapping to 0.
 */
#pragma once

#include <cstdint>  // uint32_t

/** A repeating timer. Set up with interval_timer_reset() before use. */
struct IntervalTimer {
    uint32_t interval_ms;  ///< Time between firings, in ms.
    uint32_t last_ms;      ///< When the timer last started or fired.
};

/**
 * @brief Starts (or restarts) the timer: it will next fire @p interval_ms after @p now_ms.
 *
 * @param t            Timer to set up.
 * @param interval_ms  Time between firings, in ms.
 * @param now_ms       Current time.
 */
void interval_timer_reset(IntervalTimer& t, uint32_t interval_ms, uint32_t now_ms);

/**
 * @brief True once per interval; restarts the interval when it returns true.
 *
 * Call every loop pass. If the loop was late (the interval has been passed several times
 * over), it fires once, not once per missed interval, so a stall can't cause a burst of calls.
 *
 * @param t       Timer to check.
 * @param now_ms  Current time.
 * @return True if the interval has elapsed.
 */
bool interval_timer_due(IntervalTimer& t, uint32_t now_ms);
