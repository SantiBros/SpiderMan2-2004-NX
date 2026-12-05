#pragma once
// The controls page (Remaster Mode, overlay layer 4): on the game's pause screen a hint (- Controls) in its corner,
// and - opens a page over it with the game's controls as the Switch's buttons and the port's own combinations
// (photo mode, the HUD, the port's menu, quitting) and photo mode's. Opened and closed on the game's thread
// (sm2::Pad); drawn here with the game's own fonts and button icons, kept from the pre-launch menu's art, in the menus'
// language.
#include "switch/game_art.h"
#include "switch/screen.h"

namespace sw::controls_page {

// the game's fonts, kept from the pre-launch menu's art before it goes (without them, the console's font)
void Keep(const art::Art& art);
// main thread, with the notices
void Update();
// the page (or the hint) as it would show, for the previews
void Draw(Canvas& c, bool page);

}  // namespace sw::controls_page
