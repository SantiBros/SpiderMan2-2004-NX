#pragma once
// The HUD's styles (Remaster Mode): the game's HUD texture, I_IGO_GAUGE (256x256 DXT3: the gauge's ring, its health
// and meter arcs, the spider emblem, the icons), redrawn in the looks of the HUD packs SM2 Enhanced offers for the game
// (the 2002 game's, the 2004 PSP game's, the E3 build's, an HD redraw), made at run time from the player's own copy of
// the texture: none of the game's art is in the port. The game keeps drawing its HUD as always, with the texture in
// the chosen style: found in the game's memory once it is loaded (its bytes' hash), written over in place, and the
// renderer told to upload it again.
#include <cstdint>

namespace sm2::hud_style {

// as sw::HudStyle (switch/settings.h)
enum Style : int {
    kOriginal,
    kGame2002,      // the 2002 game's: a portrait and a web-line bar for the ring, flat bars
    kStyle2002,     // the ring in dark grey with the mask in it, thicker white and darker red arcs
    kPsp2004,       // the 2004 PSP game's: the mask in a thin dark ring, a thin white arc, a green one
    kPspStyle2004,  // the game's ring with the mask in it, the health arc green
    kE3,            // the E3 build's: a silver ring with the emblem in it, a yellow arc in it, salmon red
    kHd,            // the game's own, redrawn cleaner and sharper
    kHdAlt,         // the same with the ring in another colour (red)
    kCount
};

constexpr int kSize = 256;  // the texture's width and height

// the texture in a style (kSize x kSize RGBA8, red in the low byte) from the game's own; kOriginal copies it
void Make(int style, const uint32_t* original, uint32_t* out);

// DXT3 (BC2), w and h multiples of 4: decoded to RGBA8, or encoded from it
void DecodeDxt3(const uint8_t* src, int w, int h, uint32_t* rgba);
void EncodeDxt3(const uint32_t* rgba, int w, int h, uint8_t* dst);

// the game's texture as the player's copy has it, recognised by its hash (the US and European releases share it)
bool IsGameTexture(const uint8_t* dxt3, uint32_t size);
constexpr uint32_t kTextureBytes = kSize * kSize;  // DXT3: a byte a pixel

// the style in play: set at the start and by the menus (Original Mode: kOriginal)
void Set(int style);
int Current();
// from the game's thread every frame: looks for the texture a slice of memory at a time until it is found, puts the
// style in, and checks now and then that it is still there (a reload writes the game's own over it)
void Tick();
// found in memory (for the log and the tests)
bool Found();

}  // namespace sm2::hud_style
