#include "app/LabelLayout.h"

#include <algorithm>

constexpr int SLOTS = 8;

static bool TryPlace(LabelItem& item, int lines, int size, const std::vector<Rect>& taken);

void LabelLayout::Arrange(std::vector<LabelItem>& items, int size)
{
    std::vector<Rect> taken;
    taken.reserve(items.size() * 2);
    for (const LabelItem& item : items)
        taken.push_back({ item.x - ICON_RADIUS, item.y - ICON_RADIUS, 2 * ICON_RADIUS, 2 * ICON_RADIUS });

    for (LabelItem& item : items) {
        if (TryPlace(item, 3, size, taken) || TryPlace(item, 1, size, taken))
            taken.push_back(Bounds(item.x, item.y, *item.label));
        else
            item.label->lines = 0;
    }
}

static bool TryPlace(LabelItem& item, int lines, int size, const std::vector<Rect>& taken)
{
    const int previous = item.label->slot;
    for (int i = 0; i < SLOTS; i++) {
        const Label candidate{ int8_t((previous + i) % SLOTS), uint8_t(lines) }; // the last choice first
        const Rect r = LabelLayout::Bounds(item.x, item.y, candidate);
        if (r.x < 0 || r.y < 0 || r.x + r.w > size || r.y + r.h > size) continue;
        if (std::any_of(taken.begin(), taken.end(), [&r](const Rect& t) { return t.Overlaps(r); })) continue;
        *item.label = candidate;
        return true;
    }
    return false;
}

Rect LabelLayout::Bounds(int x, int y, const Label& label)
{
    constexpr int CORNER = ICON_RADIUS + 1; // diagonal positions tuck in close
    constexpr int SIDE = ICON_RADIUS + 3;   // straight ones clear the wings and nose
    const int w = WIDTH, h = label.lines * LINE_HEIGHT;
    switch (label.slot) {
    case 0: return { x + CORNER, y + CORNER, w, h };
    case 1: return { x + SIDE, y - h / 2, w, h };
    case 2: return { x + CORNER, y - CORNER - h, w, h };
    case 3: return { x - w / 2, y - SIDE - h, w, h };
    case 4: return { x - CORNER - w, y - CORNER - h, w, h };
    case 5: return { x - SIDE - w, y - h / 2, w, h };
    case 6: return { x - CORNER - w, y + CORNER, w, h };
    default: return { x - w / 2, y + SIDE, w, h };
    }
}
