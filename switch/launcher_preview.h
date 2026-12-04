#pragma once
// The pre-launch menu's picture preview (switch/launcher.cpp, its Screen & HUD page): the Switch's screen in small, as
// the settings chosen would show the game. The game's own front-end picture stands for the game, its HUD drawn on it
// from the player's copy's HUD texture in the chosen style (src/game/hud_style.cpp); the 4:3 picture's sides as the
// renderer draws them (switch/side_previews.inc, drawn by its own shader), blurred or black; the 16:9 picture across
// the screen or letterboxed in the 4:3 one; the CRT filter's scanlines and the TV sides' tube.
#include <cstdint>
#include <vector>

#include "switch/game_art.h"
#include "switch/settings.h"

namespace sw::launcher {

// what the preview shows: the whole screen, or the HUD's corner close up (when its rows are chosen)
enum class PreviewView { Screen, Hud };

// px: w x h RGBA8 (red in the low byte), the preview drawn over it whole
void DrawPreview(const art::Art& art, const Settings& s, PreviewView view, uint32_t* px, int w, int h);

}  // namespace sw::launcher
