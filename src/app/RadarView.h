#pragma once

#include <LovyanGFX.hpp>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "app/RadarConfig.h"
#include "app/TrackedAircraft.h"

using AircraftMap = std::map<std::string, TrackedAircraft>;

enum class Button { None, Places, ZoomIn, ZoomOut, Menu };

// All drawing, and the matching "what is at this pixel" questions. Knows nothing about the
// network, the host, or which kind of display it has.
//
//   y   0- 31  button bar      drawn when it changes
//   y  34-273  radar or list   drawn in memory, sent whole
//   y 278-319  text panel      drawn when it changes
class RadarView {
public:
    static constexpr int PANEL_LINES = 4;
    using PanelText = std::array<std::string, PANEL_LINES>;

    explicit RadarView(lgfx::LovyanGFX& display) : display(display), canvas(&display), icon(&display) {}

    bool Begin(); // allocates the sprites; false if out of memory
    void DrawBar(const RadarConfig& config, Button active);
    void DrawRadar(AircraftMap& aircraft, const std::string& selected, const RadarConfig& config, uint32_t nowMs);
    void DrawList(const std::vector<std::string>& rows, int highlighted);
    void DrawPanel(const PanelText& lines, bool emphasised);
    void DrawError(const char* text);

    Button ButtonAt(int x, int y) const;
    int RowAt(int x, int y, int rowCount) const;        // -1 if none
    std::string AircraftAt(int x, int y) const;         // address, or "" if none is near
    int VisibleCount() const { return int(blips.size()); } // as of the last DrawRadar

private:
    struct Blip {
        TrackedAircraft* tracked;
        int x, y;
    };

    lgfx::LovyanGFX& display;
    lgfx::LGFX_Sprite canvas; // back buffer for the middle square
    lgfx::LGFX_Sprite icon;   // one "nose up" plane, rotated per aircraft
    std::vector<Blip> blips;  // rebuilt every frame; the selected aircraft comes first
    bool layoutDone = false;
    uint32_t layoutMs = 0;
    size_t layoutCount = 0;

    void LocateAircraft(AircraftMap& aircraft, const std::string& selected, const RadarConfig& config,
                        uint32_t nowMs);
    void ArrangeLabels(uint32_t nowMs);
    void DrawSweep(uint32_t nowMs);
    void DrawRings();
    void DrawIcon(const Blip& blip, bool selected, bool asPlane);
    void DrawLabel(const Blip& blip, bool selected);
    void PushCanvas();
};
