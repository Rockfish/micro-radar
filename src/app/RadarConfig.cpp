#include "app/RadarConfig.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

static bool EnabledUnlessFalse(const std::string& value) { return value != "false"; }

RadarConfig RadarConfig::Load(Settings& settings)
{
    RadarConfig c;
    c.places.assign(std::begin(AIRPORTS), std::end(AIRPORTS));
    const std::string lat = settings.Get("latitude");
    const std::string lon = settings.Get("longitude");
    if (!lat.empty() && !lon.empty())
        c.places.push_back({ HOME_CODE, "Home", std::atof(lat.c_str()), std::atof(lon.c_str()) });

    const std::string code = settings.Get("airport");
    for (const Place& p : c.places)
        if (code == p.code) c.place = p;

    const int range = std::atoi(settings.Get("range-nm").c_str());
    if (range > 0) c.rangeNm = std::min(range, RANGES_NM[std::size(RANGES_NM) - 1]);

    c.clientId = settings.Get("opensky-id");
    c.clientSecret = settings.Get("opensky-secret");
    c.showSweep = EnabledUnlessFalse(settings.Get("scanline"));
    c.showLabels = EnabledUnlessFalse(settings.Get("infotext"));
    c.showIcons = EnabledUnlessFalse(settings.Get("triangle"));
    return c;
}
