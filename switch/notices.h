#pragma once
#include <string>

// What the port tells the player over the game (overlay layers 2 and 3): an achievement unlocked, the HUD hidden or
// shown with - and R3, photo mode refused; and photo mode's bar with its controls and filter. In the game's text
// language: Spanish when it is Spanish, else English.
namespace sw::notices {

// at start, in Remaster Mode (Original Mode has none of this): the HUD as the settings have it. The achievements'
// file is read before, for the pre-launch menu (sm2::achievements::Load)
void Start();
// main thread, every 60th of a second or so
void Update();

}  // namespace sw::notices
