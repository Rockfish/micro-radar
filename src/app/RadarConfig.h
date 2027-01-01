#pragma once

#include <string>
#include <vector>

#include "app/Airports.h"
#include "app/Platform.h"
#include "app/Units.h"

constexpr int RANGES_NM[] = { 5, 10, 20, 40, 80 };
constexpr const char* HOME_CODE = "HOME";

struct RadarConfig {
    Place place = AIRPORTS[0];   // what the radar is centred on
    std::vector<Place> places;   // the choices: AIRPORTS, plus HOME if the user set coordinates
    int rangeNm = 20;            // centre to outer ring
    std::string clientId;
    std::string clientSecret;
    bool showSweep = true;
    bool showLabels = true;
    bool showIcons = true;       // false = dots

    double RadiusDegrees() const { return rangeNm / Units::NM_PER_DEGREE; }

    static RadarConfig Load(Settings& settings);
};
