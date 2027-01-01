#pragma once

#include <LovyanGFX.hpp>
#include <cstdint>
#include <string>

#include "app/FetchWorker.h"
#include "app/Platform.h"
#include "app/RadarConfig.h"
#include "app/RadarView.h"

// The whole program, minus the host. Time and touch are passed in rather than read, so the
// simulator and tests can drive it at any speed and get the same pixels every time.
class RadarApp {
public:
    RadarApp(lgfx::LovyanGFX& display, HttpClient& http, Settings& settings)
        : view(display), worker(http), settings(settings) {}

    void Begin();
    void Frame(uint32_t nowMs, Touch touch = {});
    void WaitForFetch() { worker.WaitUntilIdle(); } // for tests and screenshots

private:
    enum class Screen { Radar, Places, Menu };

    RadarView view;
    FetchWorker worker;
    Settings& settings;

    RadarConfig config;
    AircraftMap aircraft;
    std::string selected; // address of the aircraft shown in the panel
    Screen screen = Screen::Radar;
    bool ready = false;
    bool barChanged = true;
    bool listChanged = false;
    RadarView::PanelText shownPanel;

    int touchFrames = 0;
    int releaseFrames = 2;
    bool tapHandled = false;

    bool fetchScheduled = true;
    uint32_t scheduledFromMs = 0;
    uint32_t fetchDelayMs = 0;
    uint32_t generation = 0;    // bumped when replies in flight stop being useful
    bool rateLimited = false;
    bool haveData = false;
    bool truncated = false;
    uint32_t lastUpdateMs = 0;
    int fetchedRangeNm = 0;
    std::string lastError;

    void HandleTouch(Touch touch, uint32_t nowMs);
    void Tap(int x, int y, uint32_t nowMs);
    void TapButton(Button button, uint32_t nowMs);
    void TapList(int x, int y, uint32_t nowMs);
    void Show(Screen next);
    void ChangePlace(const Place& place, uint32_t nowMs);
    void ChangeRange(int step, uint32_t nowMs);
    void Toggle(bool& option, const char* key);

    void RefetchAfter(uint32_t delayMs, uint32_t nowMs);
    void SubmitIfDue(uint32_t nowMs);
    void CollectReply(uint32_t nowMs);
    void Merge(const std::deque<Aircraft>& latest, uint32_t nowMs);

    void DrawList();
    void DrawPanel(uint32_t nowMs);
    RadarView::PanelText SummaryText(uint32_t nowMs);
    RadarView::PanelText DetailText(const TrackedAircraft& tracked, uint32_t nowMs) const;
};
