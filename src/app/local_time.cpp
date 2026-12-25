// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file local_time.cpp @brief Eastern time. See local_time.h. */
#include "app/local_time.h"

namespace {

constexpr int32_t kSecondsPerDay = 86400;
constexpr int32_t kSecondsPerHour = 3600;
constexpr int32_t kStandardOffsetS = -5 * kSecondsPerHour;  ///< EST is five hours behind UTC.

/** A calendar date. */
struct Date {
    int year, month, day;
};

/**
 * @brief Calendar date of a day number (Howard Hinnant's civil_from_days).
 *
 * @param days  Days since 1970-01-01.
 * @return The date.
 */
Date date_of(int32_t days) {
    const int32_t z = days + 719468;  // count from 0000-03-01, so leap days fall at year ends
    const int32_t era = z / 146097;
    const int32_t doe = z - era * 146097;
    const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int32_t mp = (5 * doy + 2) / 153;
    const int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    return Date{static_cast<int>(yoe + era * 400) + (month <= 2 ? 1 : 0), month,
                static_cast<int>(doy - (153 * mp + 2) / 5 + 1)};
}

/**
 * @brief Whether US daylight saving is on: 2 am on March's second Sunday until 2 am on
 *        November's first.
 *
 * @param utc  Seconds since 1970, UTC.
 * @return True in summer time.
 */
bool daylight_saving(uint32_t utc) {
    const int32_t days = static_cast<int32_t>(utc / kSecondsPerDay);
    const Date date = date_of(days);
    if (date.month < 3 || date.month > 11) {
        return false;
    }
    if (date.month > 3 && date.month < 11) {
        return true;
    }
    const int weekday_of_first = static_cast<int>((days - (date.day - 1) + 4) % 7);  // 0 is Sunday
    const int first_sunday = 1 + (7 - weekday_of_first) % 7;
    const bool march = date.month == 3;
    const int change_day = march ? first_sunday + 7 : first_sunday;
    const uint32_t change_hour_utc = march ? 7 : 6;  // 2 am local, before the change
    const bool past = date.day > change_day ||
                      (date.day == change_day && utc % kSecondsPerDay >= change_hour_utc * kSecondsPerHour);
    return march ? past : !past;
}

}  // namespace

/** See local_time.h. */
LocalTime eastern_time(uint32_t utc) {
    const uint32_t local =
        utc + kStandardOffsetS + (daylight_saving(utc) ? kSecondsPerHour : 0);
    const Date date = date_of(static_cast<int32_t>(local / kSecondsPerDay));
    const uint32_t into_day = local % kSecondsPerDay;
    return LocalTime{date.month, date.day, static_cast<int>(into_day / kSecondsPerHour),
                     static_cast<double>(into_day) / kSecondsPerDay,
                     static_cast<int>(into_day % kSecondsPerHour / 60)};
}
