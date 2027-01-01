#include "app/RadarApp.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "app/Geo.h"
#include "app/Units.h"

void RadarApp::Begin()
{
    config = RadarConfig::Load(settings);
    if (!view.Begin()) {
        Log("[ERROR] not enough memory for the frame buffer\n");
        view.DrawError("Out of memory");
        return;
    }
    worker.Start();
    ready = true;
}

void RadarApp::Frame(uint32_t nowMs, Touch touch)
{
    if (!ready) return;
    HandleTouch(touch, nowMs);
    CollectReply(nowMs);
    SubmitIfDue(nowMs);

    if (barChanged) {
        barChanged = false;
        view.DrawBar(config, screen == Screen::Places ? Button::Places
                             : screen == Screen::Menu ? Button::Menu
                                                      : Button::None);
    }
    if (screen == Screen::Radar) view.DrawRadar(aircraft, selected, config, nowMs);
    else if (listChanged) DrawList();
    DrawPanel(nowMs);
}

// ---- touch ----

// One tap per press. Acts on the second frame of contact because a resistive panel's first
// reading is often wrong, and needs two frames of release so a flicker isn't a second tap.
void RadarApp::HandleTouch(Touch touch, uint32_t nowMs)
{
    if (touch.down) {
        releaseFrames = 0;
        if (++touchFrames >= 2 && !tapHandled) {
            tapHandled = true;
            Tap(touch.x, touch.y, nowMs);
        }
    } else if (++releaseFrames >= 2) {
        touchFrames = 0;
        tapHandled = false;
    }
}

void RadarApp::Tap(int x, int y, uint32_t nowMs)
{
    Log("[TAP] %d,%d\n", x, y);
    const Button button = view.ButtonAt(x, y);
    if (button != Button::None) TapButton(button, nowMs);
    else if (screen != Screen::Radar) TapList(x, y, nowMs);
    else selected = view.AircraftAt(x, y);
}

void RadarApp::TapButton(Button button, uint32_t nowMs)
{
    switch (button) {
    case Button::Places: Show(screen == Screen::Places ? Screen::Radar : Screen::Places); break;
    case Button::Menu: Show(screen == Screen::Menu ? Screen::Radar : Screen::Menu); break;
    case Button::ZoomIn: ChangeRange(-1, nowMs); break;
    case Button::ZoomOut: ChangeRange(+1, nowMs); break;
    case Button::None: break;
    }
}

void RadarApp::Show(Screen next)
{
    screen = next;
    barChanged = true;
    listChanged = next != Screen::Radar;
}

void RadarApp::ChangeRange(int step, uint32_t nowMs)
{
    Show(Screen::Radar);
    // The setting may hold a value that isn't on the list, so look for the next one along.
    int next = config.rangeNm;
    if (step > 0) {
        for (int r : RANGES_NM)
            if (r > config.rangeNm) { next = r; break; }
    } else {
        for (int r : RANGES_NM)
            if (r < config.rangeNm) next = r;
    }
    if (next == config.rangeNm) return;
    config.rangeNm = next;
    settings.Set("range-nm", std::to_string(next));

    // Zooming in already has the data. Zooming out needs more; wait for the tapping to stop.
    if (next > fetchedRangeNm) RefetchAfter(1000, nowMs);
}

void RadarApp::TapList(int x, int y, uint32_t nowMs)
{
    if (screen == Screen::Places) {
        const int row = view.RowAt(x, y, int(config.places.size()));
        if (row >= 0) ChangePlace(config.places[row], nowMs);
        return;
    }
    switch (view.RowAt(x, y, 6)) { // rows as listed in DrawList
    case 0: Toggle(config.showSweep, "scanline"); break;
    case 1: Toggle(config.showLabels, "infotext"); break;
    case 2: Toggle(config.showIcons, "triangle"); break;
    case 3: Show(Screen::Radar); break;
    default: break;
    }
}

void RadarApp::ChangePlace(const Place& place, uint32_t nowMs)
{
    Show(Screen::Radar);
    if (place.code == std::string(config.place.code)) return;
    config.place = place;
    settings.Set("airport", place.code);
    aircraft.clear();
    selected.clear();
    haveData = false;
    fetchedRangeNm = 0;
    RefetchAfter(0, nowMs);
}

void RadarApp::Toggle(bool& option, const char* key)
{
    option = !option;
    settings.Set(key, option ? "true" : "false");
    listChanged = true;
}

// ---- data ----

void RadarApp::RefetchAfter(uint32_t delayMs, uint32_t nowMs)
{
    generation++;
    if (rateLimited && fetchScheduled) return; // the server told us when to come back
    fetchScheduled = true;
    scheduledFromMs = nowMs;
    fetchDelayMs = delayMs;
}

void RadarApp::SubmitIfDue(uint32_t nowMs)
{
    if (!fetchScheduled || nowMs - scheduledFromMs < fetchDelayMs) return;
    fetchScheduled = false; // CollectReply schedules the next one
    worker.Submit({ config, nowMs, generation });
}

void RadarApp::CollectReply(uint32_t nowMs)
{
    const auto reply = worker.Take();
    if (!reply) return;
    const OpenSkyClient::Result& result = reply->result;
    if (reply->generation != generation) {
        // For a place or range we have left. A newer request is queued or scheduled, but it
        // must still respect a rate limit discovered by this one.
        if (!result.rateLimited) return;
    }

    lastError = result.error;
    rateLimited = result.rateLimited;
    if (result.ok) {
        Merge(result.aircraft, nowMs);
        haveData = true;
        truncated = result.truncated;
        lastUpdateMs = nowMs;
        fetchedRangeNm = reply->rangeNm;
    }
    fetchScheduled = true;
    scheduledFromMs = reply->requestedMs;
    fetchDelayMs = result.retryAfterSeconds > 0 ? uint32_t(std::min(result.retryAfterSeconds, 86400L)) * 1000
                                                : OpenSkyClient::FetchIntervalMs(config);
}

void RadarApp::Merge(const std::deque<Aircraft>& latest, uint32_t nowMs)
{
    for (auto& entry : aircraft) entry.second.inLatestReply = false;
    for (const Aircraft& ac : latest) {
        auto known = aircraft.find(ac.icao24);
        if (known == aircraft.end()) {
            aircraft.emplace(ac.icao24, TrackedAircraft(ac, nowMs));
        } else {
            known->second.Update(ac, nowMs);
            known->second.inLatestReply = true;
        }
    }
    for (auto it = aircraft.begin(); it != aircraft.end();)
        it = it->second.inLatestReply ? std::next(it) : aircraft.erase(it);
    if (!aircraft.count(selected)) selected.clear();
}

// ---- drawing ----

void RadarApp::DrawList()
{
    listChanged = false;
    std::vector<std::string> rows;
    int highlighted = -1;
    if (screen == Screen::Places) {
        for (const Place& p : config.places) {
            if (p.code == std::string(config.place.code)) highlighted = int(rows.size());
            char row[40];
            snprintf(row, sizeof row, "%-4s  %s", p.code, p.name);
            rows.push_back(row);
        }
    } else {
        rows = { std::string("Radar sweep       ") + (config.showSweep ? "ON" : "OFF"),
                 std::string("Aircraft labels   ") + (config.showLabels ? "ON" : "OFF"),
                 std::string("Aircraft shown as ") + (config.showIcons ? "PLANES" : "DOTS"),
                 "Back to radar",
                 "More: http://microradar.local",
                 "Original by Anthony Sturdy (MIT)" };
    }
    view.DrawList(rows, highlighted);
}

void RadarApp::DrawPanel(uint32_t nowMs)
{
    const auto found = aircraft.find(selected);
    const bool detail = found != aircraft.end();
    const RadarView::PanelText text = detail ? DetailText(found->second, nowMs) : SummaryText(nowMs);
    if (text == shownPanel) return;
    shownPanel = text;
    view.DrawPanel(text, detail);
}

RadarView::PanelText RadarApp::SummaryText(uint32_t nowMs)
{
    RadarView::PanelText text;
    text[0] = config.place.name;
    if (haveData) {
        char line[48];
        snprintf(line, sizeof line, "%d aircraft%s, updated %lus ago", view.VisibleCount(), truncated ? "+" : "",
                 (unsigned long)((nowMs - lastUpdateMs) / 1000));
        text[1] = line;
        text[2] = "Tap an aircraft for details";
    } else if (lastError.empty()) {
        text[1] = "Loading...";
    }
    if (!lastError.empty()) text[2] = lastError;
    return text;
}

RadarView::PanelText RadarApp::DetailText(const TrackedAircraft& tracked, uint32_t nowMs) const
{
    const Aircraft& ac = tracked.state;
    RadarView::PanelText text;
    char line[64];

    text[0] = ac.Name() + "  " + ac.country;

    const long climb = Units::FeetPerMinute(ac.verticalRate);
    const char* trend = climb > 100 ? "climbing" : climb < -100 ? "descending" : "level";
    int used = ac.hasAltitude ? snprintf(line, sizeof line, "%ld ft  %s", Units::Feet(ac.altitude), trend)
                              : snprintf(line, sizeof line, "altitude unknown  %s", trend);
    if (std::labs(climb) > 100) snprintf(line + used, sizeof line - used, " %ld ft/min", std::labs(climb));
    text[1] = line;

    used = snprintf(line, sizeof line, "%ld kt  track %03ld", Units::Knots(ac.velocity),
                    std::lround(ac.trueTrack) % 360);
    if (!ac.squawk.empty()) snprintf(line + used, sizeof line - used, "  squawk %s", ac.squawk.c_str());
    text[2] = line;

    const auto position = tracked.DisplayPosition(nowMs);
    const Geo::Bearing from =
        Geo::BearingFrom(config.place.latitude, config.place.longitude, position.first, position.second);
    snprintf(line, sizeof line, "%.1f nm from %s, bearing %03d", from.nauticalMiles, config.place.code, from.degrees);
    text[3] = line;
    return text;
}
