#include "app/OpenSkyClient.h"

#include <ArduinoJson.h>
#include <cctype>
#include <cstdio>

#include "app/Geo.h"
#include "app/StatesParser.h"

static std::string StatesUrl(const RadarConfig& config);
static std::string UrlEncode(const std::string& text);

OpenSkyClient::Result OpenSkyClient::Fetch(const RadarConfig& config, uint32_t nowMs)
{
    Result result;
    HttpHeaders headers;
    const std::string& bearer = BearerToken(config, nowMs);
    if (!bearer.empty()) headers.push_back({ "Authorization", "Bearer " + bearer });

    StatesParser parser;
    const HttpResponse response =
        http.Get(StatesUrl(config), headers, [&parser](const char* data, size_t size) { parser.Feed(data, size); });

    if (response.status == 401) token.clear(); // expired or revoked: get a new one next time
    if (response.Ok() && parser.Complete()) {
        result.ok = true;
        result.aircraft = std::move(parser.aircraft);
        result.truncated = parser.truncated;
        return result;
    }

    result.rateLimited = response.status == 429;
    result.error = result.rateLimited    ? "OpenSky: out of credits"
                 : response.Ok()         ? "OpenSky: bad response"
                 : response.status != 0  ? "OpenSky: HTTP " + std::to_string(response.status)
                                         : "OpenSky: no connection";
    // A request that never got there cost no credits, so it can be repeated soon.
    result.retryAfterSeconds = response.status == 0 ? 30 : response.retryAfterSeconds;
    Log("[WARN] %s %s\n", result.error.c_str(), response.error.c_str());
    return result;
}

const std::string& OpenSkyClient::BearerToken(const RadarConfig& config, uint32_t nowMs)
{
    constexpr uint32_t TOKEN_LIFETIME_MS = 29 * 60 * 1000; // they last 30 min
    if (config.clientId.empty() || config.clientSecret.empty()) return token;
    if (!token.empty() && nowMs - tokenFetchedMs < TOKEN_LIFETIME_MS) return token;

    token.clear();
    const HttpResponse response = http.Post(
        "https://auth.opensky-network.org/auth/realms/opensky-network/protocol/openid-connect/token",
        "grant_type=client_credentials&client_id=" + UrlEncode(config.clientId) +
            "&client_secret=" + UrlEncode(config.clientSecret),
        { { "Content-Type", "application/x-www-form-urlencoded" } });

    JsonDocument doc;
    if (response.Ok() && !deserializeJson(doc, response.body)) token = doc["access_token"] | "";
    if (token.empty()) Log("[ERROR] OpenSky login failed, HTTP %d; continuing anonymously\n", response.status);
    tokenFetchedMs = nowMs;
    return token;
}

static std::string StatesUrl(const RadarConfig& config)
{
    const Geo::Box box = Geo::BoundingBox(config.place.latitude, config.place.longitude, config.RadiusDegrees());
    char url[200];
    snprintf(url, sizeof url,
             "https://opensky-network.org/api/states/all?lamin=%.4f&lamax=%.4f&lomin=%.4f&lomax=%.4f",
             box.latMin, box.latMax, box.lonMin, box.lonMax);
    return url;
}

static std::string UrlEncode(const std::string& text)
{
    std::string out;
    for (unsigned char c : text) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += char(c);
        } else {
            char hex[4];
            snprintf(hex, sizeof hex, "%%%02X", c);
            out += hex;
        }
    }
    return out;
}

uint32_t OpenSkyClient::FetchIntervalMs(const RadarConfig& config)
{
    constexpr uint32_t MS_PER_DAY = 24u * 60 * 60 * 1000;
    const bool registered = !config.clientId.empty() && !config.clientSecret.empty();
    const uint32_t credits = (registered ? 4000 : 400) - 3; // small margin for reboots
    return MS_PER_DAY / credits *
           Geo::CreditCost(Geo::BoundingBox(config.place.latitude, config.place.longitude, config.RadiusDegrees()));
}
