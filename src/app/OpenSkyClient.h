#pragma once

#include <cstdint>
#include <deque>
#include <string>

#include "app/Aircraft.h"
#include "app/Platform.h"
#include "app/RadarConfig.h"

class OpenSkyClient {
public:
    explicit OpenSkyClient(HttpClient& http) : http(http) {}

    struct Result {
        bool ok = false;
        std::deque<Aircraft> aircraft;
        bool truncated = false;
        std::string error;          // short enough for the status line
        long retryAfterSeconds = 0; // 0 = wait the normal interval
        bool rateLimited = false;
    };

    Result Fetch(const RadarConfig& config, uint32_t nowMs);

    // Interval that spreads the daily credit allowance evenly over 24 h.
    static uint32_t FetchIntervalMs(const RadarConfig& config);

private:
    HttpClient& http;
    std::string token;
    uint32_t tokenFetchedMs = 0;

    const std::string& BearerToken(const RadarConfig& config, uint32_t nowMs);
};
