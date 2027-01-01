#pragma once

#include <cmath>

namespace Units {
    inline long Feet(float metres) { return std::lround(metres * 3.28084f); }
    inline long Knots(float metresPerSecond) { return std::lround(metresPerSecond * 1.94384f); }
    inline long FeetPerMinute(float metresPerSecond) { return std::lround(metresPerSecond * 196.850f); }
    constexpr double NM_PER_DEGREE = 60.0; // of latitude
}
