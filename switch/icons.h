#pragma once
#include <cstdint>

#include "switch/screen.h"

// The achievements' icons (switch/achievement_icons.h, drawn in tools/art/achievement_icons.py), on a tile of their
// own: in colour with a border of `accent` once unlocked, grey while locked.
namespace sw::icons {

// the tile's side for an icon drawn `scale` times its 16 pixels
int TileSize(int scale);
// the tile with its top left at x, y; an id with no icon draws the tile alone
void DrawTile(Canvas& c, int x, int y, const char* id, int scale, bool unlocked, uint32_t accent);

}  // namespace sw::icons
