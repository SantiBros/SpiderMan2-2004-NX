#pragma once
// The game's button icons as the Switch's buttons: the font I_BUTTON_ICONS (256x64 DXT3) draws the game's prompts
// with the Xbox's buttons, so each icon is redrawn as the Switch button that does it with the port's controls:
//   - A, B, X and Y by the Buttons setting: by position (the default) the game's A, the bottom button, is the Switch's
//     B, so its icon shows B; by letter A shows A
//   - the triggers (the game's L and R) show ZL and ZR, the white and black buttons L and R (as the port maps them),
//     Start and Back + and -
// Made at run time from the player's own copy of the texture (the US and European releases share it): none of the
// game's art is in the port. In the game the texture is found in memory and written over in place (as the HUD's
// styles do); the pre-launch menu redraws its copy of the font's picture the same way.
#include <cstdint>

namespace sm2::button_icons {

constexpr int kWidth = 256, kHeight = 64;  // the font's picture
constexpr uint32_t kTextureBytes = kWidth * kHeight;  // DXT3: a byte a pixel

// as sw::Buttons (switch/settings.h)
enum Layout : int { kByPosition, kByLetter };

// the picture (kWidth x kHeight RGBA8, red in the low byte) with the Switch's buttons, from the game's own
void Make(int layout, const uint32_t* original, uint32_t* out);

// the game's texture (its blocks, without the DDS header), recognised by its hash
bool IsGameTexture(const uint8_t* dxt3, uint32_t size);

// the layout in play: set at the start and by the menus
void SetLayout(int layout);
int CurrentLayout();
// from the game's thread every frame, in both modes: looks for the texture a slice of memory at a time until it is
// found, writes the icons in, and checks now and then that they are still there (a reload writes the game's back)
void Tick();
bool Found();

}  // namespace sm2::button_icons
