// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file santa.cpp @brief The sleigh's flight. See santa.h. */
#include "app/santa.h"

namespace {

constexpr GeoPoint kNorthPole{90.0, 0.0};
constexpr int kCruiseAltitudeFt = 36000;
constexpr int kCruiseSpeedMph = 562;
constexpr long kPresents = 2100000000L;  ///< About one for every child.

}  // namespace

/** See santa.h. */
SantaLeg santa_leg(const LocalTime& time) {
    if (time.month != 12) {
        return SantaLeg::kNone;
    }
    return time.day == 24 ? SantaLeg::kInbound : time.day == 25 ? SantaLeg::kOutbound : SantaLeg::kNone;
}

/** See santa.h. */
SantaStatus santa_status(const LocalTime& time, GeoPoint home) {
    const SantaLeg leg = santa_leg(time);
    const double total_km = geo::distance_km(kNorthPole, home);
    const int wobble = (time.hour * 7) % 5;  // so the numbers aren't the same all day
    const long presents =
        leg == SantaLeg::kInbound ? static_cast<long>(kPresents * (1.0 - time.day_fraction)) : 0;
    return SantaStatus{leg,
                       time.day_fraction,
                       total_km * (1.0 - time.day_fraction),
                       total_km * (leg == SantaLeg::kInbound ? 1.0 - time.day_fraction : time.day_fraction),
                       kCruiseAltitudeFt + wobble * 200,
                       kCruiseSpeedMph + wobble * 3,
                       presents};
}
