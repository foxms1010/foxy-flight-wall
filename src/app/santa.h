// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file santa.h
 * @brief Where Santa's sleigh is: flying home on Christmas Eve, back north on Christmas Day.
 */
#pragma once

#include "app/geo.h"
#include "app/local_time.h"

/** Which way the sleigh is going today. */
enum class SantaLeg { kNone, kInbound, kOutbound };

/** The sleigh's made-up but believable numbers at one moment. */
struct SantaStatus {
    SantaLeg leg;
    double progress;      ///< Share of the leg flown, 0 to 1.
    double remaining_km;  ///< Distance still to go.
    double from_home_km;  ///< How far the sleigh is from home.
    int altitude_ft;
    int speed_mph;
    long presents;        ///< Still on board on the way in; none on the way back.
};

/** @return The leg flown on that date. */
SantaLeg santa_leg(const LocalTime& time);

/**
 * @brief The sleigh's status.
 *
 * @param time  Local date and time; the leg takes the whole day.
 * @param home  Where it is flying to or from.
 * @return Its numbers; leg is kNone on any other day.
 */
SantaStatus santa_status(const LocalTime& time, GeoPoint home);
