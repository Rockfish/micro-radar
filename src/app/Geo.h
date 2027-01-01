#pragma once

#include <algorithm>
#include <cmath>
#include <utility>

// Local flat-earth maths. Good to well under a pixel at the radii this app allows.
namespace Geo {
    constexpr double DEG_TO_RADIANS = 3.14159265358979323846 / 180.0;
    constexpr double METRES_PER_DEGREE = 111320.0;

    // A degree of longitude shrinks by this factor away from the equator.
    inline double LongitudeScale(double latitude)
    {
        return std::max(0.01, std::cos(latitude * DEG_TO_RADIANS));
    }

    struct Box { double latMin, latMax, lonMin, lonMax; };

    // Square on the ground, so wider than tall in degrees.
    inline Box BoundingBox(double lat, double lon, double radius)
    {
        const double lonRadius = radius / LongitudeScale(lat);
        return { lat - radius, lat + radius, lon - lonRadius, lon + lonRadius };
    }

    // OpenSky's published price list for /states/all, by box area in square degrees.
    inline int CreditCost(const Box& box)
    {
        const double area = (box.latMax - box.latMin) * (box.lonMax - box.lonMin);
        return area <= 25 ? 1 : area <= 100 ? 2 : area <= 400 ? 3 : 4;
    }

    // Returns pixel offset from the radar centre; +y is down.
    inline std::pair<float, float> Project(double lat, double lon, double centreLat, double centreLon,
                                           double radius, float radiusPx)
    {
        const double east = (lon - centreLon) * LongitudeScale(centreLat);
        const double north = lat - centreLat;
        return { float(east / radius * radiusPx), float(-north / radius * radiusPx) };
    }

    struct Bearing { double nauticalMiles; int degrees; };

    inline Bearing BearingFrom(double fromLat, double fromLon, double lat, double lon)
    {
        const double east = (lon - fromLon) * LongitudeScale(fromLat);
        const double north = lat - fromLat;
        const int degrees = int(std::lround(std::atan2(east, north) / DEG_TO_RADIANS) + 360) % 360;
        return { std::hypot(east, north) * 60.0, degrees };
    }
}
