#pragma once

#include <cstdint>
#include <vector>

// Where an aircraft's text goes relative to its icon.
struct Label {
    int8_t slot = 0;   // one of eight positions around the icon
    uint8_t lines = 0; // 3 = callsign, altitude, speed; 1 = callsign only; 0 = no room
};

struct Rect {
    int x, y, w, h;
    bool Overlaps(const Rect& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};

struct LabelItem {
    int x, y;     // icon centre
    Label* label; // in: last choice; out: new choice
};

namespace LabelLayout {
    constexpr int CHAR_WIDTH = 6;
    constexpr int LINE_HEIGHT = 9;
    constexpr int WIDTH = 8 * CHAR_WIDTH; // longest callsign
    constexpr int ICON_RADIUS = 6;

    // Chooses labels that cover no icon, no other label, and stay inside size x size.
    // Earlier items win, so pass the most important first.
    void Arrange(std::vector<LabelItem>& items, int size);

    Rect Bounds(int x, int y, const Label& label);
}
