#pragma once

#include <string>

// One airborne OpenSky state vector (the fields we use). Units are as delivered: metres, m/s,
// degrees. Converted to feet and knots only for display, in Units.h.
struct Aircraft {
    std::string icao24;      // [0]  24-bit transponder address, the stable key
    std::string callsign;    // [1]  trailing spaces removed; may be empty
    std::string country;     // [2]
    long  timePosition = 0;  // [3]  unix time of last position
    long  lastContact = 0;   // [4]  unix time of last message of any kind
    double longitude = 0;    // [5]
    double latitude = 0;     // [6]
    bool  hasAltitude = false;
    float altitude = 0;      // [7]  barometric, else [13] geometric
    float velocity = 0;      // [9]
    float trueTrack = 0;     // [10] clockwise from north
    float verticalRate = 0;  // [11] positive = climbing
    std::string squawk;      // [14]

    const std::string& Name() const { return callsign.empty() ? icao24 : callsign; }
};
