#pragma once
#include <string>

// What the port tells the player over the game (overlay layers 2 and 3): an achievement unlocked, the HUD hidden or
// shown with - and R3, photo mode refused; and photo mode's bar with its controls and filter. In the game's text
// language: Spanish when it is Spanish, else English.
namespace sw::notices {

// at start: the achievements' file read, the HUD as the settings have it
void Start(const std::string& achievements_path);
// main thread, every 60th of a second or so
void Update();

}  // namespace sw::notices
