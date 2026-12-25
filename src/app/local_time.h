// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file local_time.h
 * @brief US Eastern date and time from a UTC clock, including daylight saving.
 */
#pragma once

#include <cstdint>  // uint32_t

/** A moment as a clock on the wall shows it. */
struct LocalTime {
    int month;           ///< 1 to 12.
    int day;             ///< 1 to 31.
    int hour;            ///< 0 to 23.
    double day_fraction; ///< How much of the day has passed, 0 to 1.
    int minute;          ///< 0 to 59.
};

/**
 * @brief Converts to US Eastern time.
 *
 * @param utc  Seconds since 1970-01-01 00:00 UTC.
 * @return The date and time in New York.
 */
LocalTime eastern_time(uint32_t utc);
