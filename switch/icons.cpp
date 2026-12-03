#include "switch/icons.h"

#include <cstring>

#include "switch/achievement_icons.h"

namespace sw::icons {

namespace {

constexpr uint32_t kTile = 0xFF563428u;      // a little lighter than the panels' blue
constexpr uint32_t kTileLocked = 0xFF3A2A22u;
constexpr uint32_t kBorderLocked = 0xFF5A5A5Au;
constexpr int kPad = 2;

const Icon* Find(const char* id) {
    for (const Icon& i : kIcons)
        if (!std::strcmp(i.id, id)) return &i;
    return nullptr;
}

// grey for a locked one: its lightness, darkened
uint32_t Locked(uint32_t c) {
    uint32_t r = c & 0xFF, g = c >> 8 & 0xFF, b = c >> 16 & 0xFF;
    uint32_t l = (r * 77 + g * 151 + b * 28) >> 8;
    l = l * 55 / 100 + 20;
    uint32_t lb = l + 6 > 255 ? 255 : l + 6;
    return 0xFF000000u | lb << 16 | l << 8 | l;
}

}  // namespace

int TileSize(int scale) { return 16 * scale + 2 * kPad; }

void DrawTile(Canvas& c, int x, int y, const char* id, int scale, bool unlocked, uint32_t accent) {
    const int s = TileSize(scale);
    // the border, its corners cut for a rounder tile
    c.Rect(x + 1, y, x + s - 1, y + s, unlocked ? accent : kBorderLocked);
    c.Rect(x, y + 1, x + s, y + s - 1, unlocked ? accent : kBorderLocked);
    c.Rect(x + 1, y + 1, x + s - 1, y + s - 1, unlocked ? kTile : kTileLocked);
    const Icon* icon = Find(id);
    if (!icon) return;
    const int ox = x + kPad, oy = y + kPad;
    for (int py = 0; py < 16; py++)
        for (int px = 0; px < 16; px++) {
            uint8_t v = icon->px[py * 16 + px];
            if (!v) continue;
            uint32_t col = unlocked ? kPalette[v] : Locked(kPalette[v]);
            c.Rect(ox + px * scale, oy + py * scale, ox + (px + 1) * scale, oy + (py + 1) * scale, col);
        }
}

}  // namespace sw::icons
