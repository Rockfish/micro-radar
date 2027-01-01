#include "app/RadarView.h"

#include <cmath>
#include <utility>

#include "app/Geo.h"
#include "app/PlaneIcon.h"

constexpr int BAR_HEIGHT = 32;
constexpr int CANVAS_SIZE = 240;
constexpr int CANVAS_TOP = 34;
constexpr int CENTRE = CANVAS_SIZE / 2 - 1;
constexpr int OUTER = CANVAS_SIZE / 2 - 1;
constexpr int PANEL_TOP = 278;
constexpr int PANEL_LINE_HEIGHT = 11;
constexpr int PANEL_LEFT = 3;
constexpr int PANEL_COLUMNS = 39;

struct BarItem { Button button; int x, w; };
constexpr BarItem BAR[] = {
    { Button::Places, 0, 64 },
    { Button::ZoomIn, 66, 40 },
    { Button::None, 108, 44 }, // range readout
    { Button::ZoomOut, 154, 40 },
    { Button::Menu, 196, 44 },
};

static uint32_t Green(uint8_t level) { return lgfx::color888(0, level, 0); }
static uint32_t Highlight() { return lgfx::color888(255, 255, 0); }

bool RadarView::Begin()
{
    display.fillScreen(Green(0));

    // 8 bpp: 57,600 bytes. At 16 bpp this would be 115,200 contiguous bytes, which an ESP32
    // without PSRAM can't reliably provide once Wi-Fi is up.
    canvas.setColorDepth(8);
    if (!canvas.createSprite(CANVAS_SIZE, CANVAS_SIZE)) return false;
    canvas.setTextWrap(false); // otherwise text at the right edge continues at the left

    icon.setColorDepth(16);
    if (!icon.createSprite(PLANE_ICON_SIZE, PLANE_ICON_SIZE)) return false;
    icon.setSwapBytes(true);
    icon.pushImage(0, 0, PLANE_ICON_SIZE, PLANE_ICON_SIZE, planeUp);
    icon.setPivot(PLANE_ICON_SIZE / 2.0f, PLANE_ICON_SIZE / 2.0f);
    return true;
}

void RadarView::DrawBar(const RadarConfig& config, Button active)
{
    const std::string range = std::to_string(config.rangeNm) + "nm";
    for (const BarItem& item : BAR) {
        const char* text = item.button == Button::Places    ? config.place.code
                           : item.button == Button::ZoomIn  ? "+"
                           : item.button == Button::ZoomOut ? "-"
                           : item.button == Button::Menu    ? "MENU"
                                                            : range.c_str();
        const bool pressed = item.button != Button::None && item.button == active;
        display.fillRect(item.x, 0, item.w, BAR_HEIGHT, Green(pressed ? 160 : 0));
        if (item.button != Button::None)
            display.drawRoundRect(item.x, 0, item.w, BAR_HEIGHT, 4, Green(120));
        display.setTextSize(item.button == Button::None || item.button == Button::Menu ? 1 : 2);
        display.setTextColor(pressed ? Green(0) : Green(255));
        display.drawCenterString(text, item.x + item.w / 2, (BAR_HEIGHT - display.fontHeight()) / 2);
    }
    display.setTextSize(1);
}

Button RadarView::ButtonAt(int x, int y) const
{
    if (y < 0 || y >= CANVAS_TOP) return Button::None;
    for (const BarItem& item : BAR)
        if (x >= item.x && x < item.x + item.w) return item.button;
    return Button::None;
}

void RadarView::DrawRadar(AircraftMap& aircraft, const std::string& selected, const RadarConfig& config,
                          uint32_t nowMs)
{
    LocateAircraft(aircraft, selected, config, nowMs);
    if (config.showLabels) ArrangeLabels(nowMs);

    canvas.fillScreen(Green(0));
    if (config.showSweep) DrawSweep(nowMs);
    DrawRings();
    if (config.showLabels)
        for (const Blip& b : blips) DrawLabel(b, b.tracked->state.icao24 == selected);
    for (const Blip& b : blips) DrawIcon(b, b.tracked->state.icao24 == selected, config.showIcons);
    PushCanvas();
}

void RadarView::LocateAircraft(AircraftMap& aircraft, const std::string& selected, const RadarConfig& config,
                               uint32_t nowMs)
{
    blips.clear();
    for (auto& entry : aircraft) {
        TrackedAircraft& tracked = entry.second;
        const auto position = tracked.DisplayPosition(nowMs);
        const auto offset = Geo::Project(position.first, position.second, config.place.latitude,
                                         config.place.longitude, config.RadiusDegrees(), OUTER);
        if (fabsf(offset.first) > OUTER || fabsf(offset.second) > OUTER) continue;
        blips.push_back({ &tracked, CENTRE + int(lroundf(offset.first)), CENTRE + int(lroundf(offset.second)) });
        if (entry.first == selected) std::swap(blips.front(), blips.back());
    }
}

// Twice a second is plenty, as labels follow their aircraft in between. It compares every label
// with every other, so it is too slow to do each frame in a busy sky.
void RadarView::ArrangeLabels(uint32_t nowMs)
{
    if (layoutDone && blips.size() == layoutCount && nowMs - layoutMs < 500) return;
    layoutDone = true;
    layoutMs = nowMs;
    layoutCount = blips.size();

    std::vector<LabelItem> items;
    items.reserve(blips.size());
    for (const Blip& b : blips) items.push_back({ b.x, b.y, &b.tracked->label });
    LabelLayout::Arrange(items, CANVAS_SIZE);
}

void RadarView::DrawSweep(uint32_t nowMs)
{
    constexpr int TRAIL_LINES = 21;
    constexpr float TRAIL_STEP = 0.0417f; // radians; 5 px at the outer ring
    constexpr uint32_t PERIOD_MS = 18850;
    const float start = (nowMs % PERIOD_MS) * (2 * float(M_PI) / PERIOD_MS);

    for (int i = 0; i <= TRAIL_LINES; i++) {
        const float angle = start + i * TRAIL_STEP;
        const uint8_t level = i == TRAIL_LINES ? 200 : i * 128 / (TRAIL_LINES - 1);
        canvas.drawLine(CENTRE, CENTRE, lroundf(CENTRE + cosf(angle) * OUTER), lroundf(CENTRE + sinf(angle) * OUTER),
                        Green(level));
    }
}

void RadarView::DrawRings()
{
    auto ring = [this](int radius, uint8_t level) {
        canvas.fillArc(CENTRE, CENTRE, radius - 1, radius, 0, 360, Green(level));
    };
    ring(OUTER, 200);
    ring(OUTER / 2, 64); // half range
    canvas.drawFastHLine(CENTRE - 4, CENTRE, 9, Green(160));
    canvas.drawFastVLine(CENTRE, CENTRE - 4, 9, Green(160));
}

void RadarView::DrawLabel(const Blip& blip, bool selected)
{
    const Label& label = blip.tracked->label;
    if (label.lines == 0) return;
    const Aircraft& state = blip.tracked->state;
    const Rect r = LabelLayout::Bounds(blip.x, blip.y, label);

    canvas.setTextSize(1);
    canvas.setTextColor(selected ? Highlight() : Green(160));
    canvas.drawString(state.Name().c_str(), r.x, r.y);
    if (label.lines < 3) return;
    canvas.setCursor(r.x, r.y + LabelLayout::LINE_HEIGHT);
    if (state.hasAltitude) canvas.printf("%ldft", Units::Feet(state.altitude));
    canvas.setCursor(r.x, r.y + 2 * LabelLayout::LINE_HEIGHT);
    canvas.printf("%ldkt", Units::Knots(state.velocity));
}

void RadarView::DrawIcon(const Blip& blip, bool selected, bool asPlane)
{
    if (selected) canvas.drawCircle(blip.x, blip.y, 10, Highlight());
    if (asPlane)
        icon.pushRotateZoom(&canvas, blip.x, blip.y, blip.tracked->state.trueTrack, 1.0f, 1.0f,
                            PLANE_ICON_TRANSPARENT);
    else
        canvas.fillCircle(blip.x, blip.y, 3, Green(255));
}

void RadarView::PushCanvas()
{
    canvas.pushSprite((display.width() - CANVAS_SIZE) / 2, CANVAS_TOP);
}

std::string RadarView::AircraftAt(int x, int y) const
{
    constexpr int REACH = 20; // px, about 3.5 mm: a fingertip on a resistive panel is imprecise
    int best = REACH * REACH + 1;
    std::string found;
    for (const Blip& b : blips) {
        const int dx = b.x - x, dy = b.y - (y - CANVAS_TOP);
        const int distance = dx * dx + dy * dy;
        if (distance < best) {
            best = distance;
            found = b.tracked->state.icao24;
        }
    }
    return found;
}

void RadarView::DrawList(const std::vector<std::string>& rows, int highlighted)
{
    const int height = CANVAS_SIZE / int(rows.size());
    canvas.fillScreen(Green(0));
    canvas.setTextSize(1);
    for (int i = 0; i < int(rows.size()); i++) {
        const bool on = i == highlighted;
        const int top = i * height;
        if (on) canvas.fillRoundRect(0, top, CANVAS_SIZE, height - 2, 4, Green(160));
        canvas.drawRoundRect(0, top, CANVAS_SIZE, height - 2, 4, Green(96));
        canvas.setTextColor(on ? Green(0) : Green(255));
        canvas.drawString(rows[i].c_str(), 12, top + (height - 2 - canvas.fontHeight()) / 2);
    }
    PushCanvas();
}

int RadarView::RowAt(int x, int y, int rowCount) const
{
    if (x < 0 || x >= CANVAS_SIZE || y < CANVAS_TOP || rowCount == 0) return -1;
    const int row = (y - CANVAS_TOP) / (CANVAS_SIZE / rowCount);
    return row < rowCount ? row : -1;
}

void RadarView::DrawPanel(const PanelText& lines, bool emphasised)
{
    display.setTextSize(1);
    for (int i = 0; i < PANEL_LINES; i++) {
        // Full-width text with a background colour replaces the old line without a flicker.
        std::string text = lines[i];
        text.resize(PANEL_COLUMNS, ' ');
        display.setTextColor(i == 0 ? (emphasised ? Highlight() : Green(255)) : Green(160), Green(0));
        display.drawString(text.c_str(), PANEL_LEFT, PANEL_TOP + i * PANEL_LINE_HEIGHT);
    }
}

void RadarView::DrawError(const char* text)
{
    display.fillScreen(Green(0));
    display.setTextSize(1);
    display.setTextColor(Green(255));
    display.drawCenterString(text, display.width() / 2, display.height() / 2);
}
