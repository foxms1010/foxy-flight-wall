// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file demo_details.cpp
 * @brief The made-up sample data. See demo_details.h.
 */
#include "app/demo_details.h"

#include <cstdio>   // snprintf
#include <cstring>  // strcmp

namespace demo {
namespace {

/** An airport: its code and position. */
struct Airport {
    const char* iata;  ///< Three-letter code.
    float lat_deg;     ///< Latitude.
    float lon_deg;     ///< Longitude.
};

// Public airport positions, rounded.
constexpr Airport kAtl{"ATL", 33.64f, -84.43f};  ///< Atlanta.
constexpr Airport kBos{"BOS", 42.36f, -71.01f};  ///< Boston.
constexpr Airport kClt{"CLT", 35.21f, -80.94f};  ///< Charlotte.
constexpr Airport kDfw{"DFW", 32.90f, -97.04f};  ///< Dallas-Fort Worth.
constexpr Airport kLax{"LAX", 33.94f, -118.41f};  ///< Los Angeles.
constexpr Airport kOrd{"ORD", 41.98f, -87.90f};  ///< Chicago O'Hare.

/** One sample. Empty strings and nullptr airports mean "not listed". */
struct Sample {
    const char* callsign;      ///< Demo flight this belongs to.
    const char* airline;       ///< Operating airline; "" for a private flight.
    const Airport* origin;     ///< Departure airport, or nullptr.
    const Airport* destination;  ///< Arrival airport, or nullptr.
    const char* type;          ///< Aircraft maker and model.
    const char* owner;         ///< Registered owner; "" if not needed.
};

/** The samples. Callsigns not listed here keep a blank card, like an unanswered lookup. */
constexpr Sample kSamples[] = {
    {"SWA1188", "Southwest Airlines", &kAtl, &kDfw, "Boeing 737-700", ""},
    {"DAL1132", "Delta Air Lines", &kBos, &kAtl, "Boeing 737-900", ""},
    {"DAL1263", "Delta Air Lines", &kAtl, &kDfw, "Airbus A321", ""},
    {"SWA249", "Southwest Airlines", &kAtl, &kDfw, "Boeing 737-800", ""},
    {"DAL2388", "Delta Air Lines", &kAtl, &kOrd, "Airbus A220-300", ""},
    {"DAL1793", "Delta Air Lines", &kAtl, &kLax, "Boeing 757-200", ""},
    {"DAL2498", "Delta Air Lines", &kAtl, &kBos, "Boeing 737-800", ""},
    {"DAL1874", "Delta Air Lines", &kAtl, &kClt, "Airbus A320", ""},
    {"JIA5543", "PSA Airlines", &kClt, &kDfw, "Bombardier CRJ-900", ""},
    {"EDV5076", "Endeavor Air", nullptr, nullptr, "Bombardier CRJ-900", ""},  // route unknown
    {"AAL2640", "American Airlines", &kDfw, &kClt, "Boeing 737-800", ""},
    {"EJA23", "", nullptr, nullptr, "Cessna Citation Latitude", "Example Jet Charter LLC"},
};

/**
 * @brief Copies one sample into a flight, as if both lookups had answered.
 *
 * @param sample  Data to copy.
 * @param flight  Flight to fill.
 */
void apply(const Sample& sample, Flight& flight) {
    FlightRoute& route = flight.route;
    route.known = true;
    route.checked = true;
    snprintf(route.airline, sizeof(route.airline), "%s", sample.airline);
    if (sample.origin != nullptr && sample.destination != nullptr) {
        snprintf(route.origin_iata, sizeof(route.origin_iata), "%s", sample.origin->iata);
        snprintf(route.destination_iata, sizeof(route.destination_iata), "%s", sample.destination->iata);
        route.has_airports = true;
        route.origin_lat_deg = sample.origin->lat_deg;
        route.origin_lon_deg = sample.origin->lon_deg;
        route.destination_lat_deg = sample.destination->lat_deg;
        route.destination_lon_deg = sample.destination->lon_deg;
    }
    flight.aircraft.known = true;
    snprintf(flight.aircraft.type, sizeof(flight.aircraft.type), "%s", sample.type);
    snprintf(flight.aircraft.owner, sizeof(flight.aircraft.owner), "%s", sample.owner);
}

}  // namespace

/** @brief Matches flights to samples by callsign. See demo_details.h. */
void add_sample_details(Flight* flights, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        for (const Sample& sample : kSamples) {
            if (strcmp(flights[i].callsign, sample.callsign) == 0) {
                apply(sample, flights[i]);
                break;
            }
        }
    }
}

}  // namespace demo
