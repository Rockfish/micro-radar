#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "app/Aircraft.h"
#include "app/Geo.h"
#include "app/LabelLayout.h"

// Adds motion between fetches, which are 22 s to 4 min apart: dead-reckons from the last
// report, and eases from the old estimate to the new one when a report arrives.
struct TrackedAircraft {
    Aircraft state;
    uint32_t receivedMs;
    bool inLatestReply = true;
    Label label; // kept between frames so labels don't hop around

    TrackedAircraft(const Aircraft& ac, uint32_t nowMs)
        : state(ac), receivedMs(nowMs), blendStartMs(nowMs), blending(false) {}

    void Update(const Aircraft& next, uint32_t nowMs)
    {
        blendFrom = DisplayPosition(nowMs);
        blendStartMs = nowMs;
        blending = true;
        state = next;
        receivedMs = nowMs;
    }

    std::pair<double, double> DisplayPosition(uint32_t nowMs) const
    {
        const auto target = PredictedPosition(nowMs);
        constexpr float BLEND_MS = 6667.0f;
        const float alpha = blending ? std::min((nowMs - blendStartMs) / BLEND_MS, 1.0f) : 1.0f;
        const float t = alpha * alpha * (3.0f - 2.0f * alpha); // smoothstep
        if (t >= 1.0f) return target;
        return { blendFrom.first + t * (target.first - blendFrom.first),
                 blendFrom.second + t * (target.second - blendFrom.second) };
    }

private:
    std::pair<double, double> blendFrom{};
    uint32_t blendStartMs;
    bool blending;

    std::pair<double, double> PredictedPosition(uint32_t nowMs) const
    {
        double seconds = (nowMs - receivedMs) / 1000.0;
        if (state.timePosition > 0 && state.lastContact > state.timePosition)
            seconds += state.lastContact - state.timePosition;

        const double track = state.trueTrack * Geo::DEG_TO_RADIANS;
        const double degrees = state.velocity * seconds / Geo::METRES_PER_DEGREE;
        return { state.latitude + degrees * std::cos(track),
                 state.longitude + degrees * std::sin(track) / Geo::LongitudeScale(state.latitude) };
    }
};
