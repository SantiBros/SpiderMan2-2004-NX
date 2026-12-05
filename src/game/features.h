#pragma once
// The port's own features over the game (src/game/features.cpp): the HUD hidden or shown, photo mode, and the
// achievements' reading (src/game/achievements.h). The game's thread drives them; the Switch's screen code reads
// their state from its own.
#include <cstdint>
#include <vector>

#include "core/input.h"

namespace sm2 {

// each polled pad before the game gets it (app::GameInfo::pad): the HUD button, photo mode, achievements
void Pad(int port, input::Pad& pad);

// Remaster Mode (the default): all of the above. Original Mode (off): none of it, the game as it was released; the
// pre-launch menu sets it before boot
void SetRemaster(bool on);
bool Remaster();
// Remaster Mode's functions here, each turned off on its own on the Remaster page of the menu before the game
// (switch/settings.h's RemasterFunction): photo mode, the HUD button (off, the HUD shown) and unlocking achievements.
// With photo mode and the HUD button both off, - goes straight to the game, as in Original Mode
void SetFunctions(bool photo_mode, bool hud_button, bool achievements);

// what happened, for the Switch's notices
enum class Event : uint8_t {
    HudHidden,      // - and R3: the HUD hidden
    HudShown,
    PhotoOn,        // - and L3: photo mode opened
    PhotoOff,
    PhotoRefused,   // asked for where the game can't pause (menus, cutscenes, loading)
    PhotoTurnedOff, // - and L3 with photo mode turned off in the settings
};
std::vector<Event> TakeEvents();

// the HUD (health, map, prompts and messages: the game's whole interface) hidden by the player; set at start from
// the settings
bool HudHidden();
void SetHudHidden(bool hidden);

// Spider-Man in play: a level running, not paused, no cutscene, no front-end screen, no photo mode (save states)
bool InPlay();

// The controls page (Remaster Mode): on the game's pause screen, - opens a page of the controls, the game's and the
// port's own (its combinations); -, + or the game's B close it, and the game gets nothing while it is open. Turned
// off on the Remaster page of the menu before the game, - is the game's there again
void SetControlsPage(bool on);
bool ControlsPageOn();
// the game's pause screen is up (a level paused under a frontend screen, not photo mode): the page's hint shows
bool PauseScreenUp();
// the page is open
bool ControlsPageShown();

// photo mode: the game paused under a free camera, without the HUD, with a filter over the picture
bool PhotoOn();
// 0 none, 1 black and white, 2 sepia, 3 comic, 4 vintage, 5 noir, 6 vivid
int PhotoFilter();
const char* PhotoFilterName(int filter, int lang);  // lang 0 English, 1 Spanish; UTF-8
constexpr int kPhotoFilters = 7;
// the help bar shown (D-pad up hides and shows it)
bool PhotoHelp();
// the camera's zoom, 1 the game's own field of view
float PhotoZoom();

}  // namespace sm2
