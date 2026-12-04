#pragma once
// The game's own menu art, read from the player's copy when the port starts (nothing of it is in the port): the
// front end's and the pause menu's panels (their quads, as the game draws them), the fonts the game writes its menus
// with, its button icons and the front end's pictures. The pre-launch menu (switch/launcher) is drawn with them.
//
// data/packs/amalga_xb.pak: a table of regions (56-byte records from 0x30: name, offset, size; the offsets count from
// 0x8800), each region a directory of 40-byte records (name, type << 24, offset, size) whose offsets count from the
// region's data (the u32 at +0x18). The types index the game's extension table: 4 .DDS (a DDS file: DXT1, 3 or 5), 13
// .FDF (a font's text description), 14 .PANEL (a menu: named elements of quads, with the screen's vertices at 640x480).
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sw::art {

// RGBA8, red in the low byte, alpha in the top one (as sw::Canvas)
struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    bool Empty() const { return px.empty(); }
};

struct Glyph {
    int x = 0, y = 0;    // its picture's top left in the texture
    int w = 0;           // the pen's advance
    int gx = 0, gy = 0;  // where its picture goes from the cell's top left
    int gw = 0, gh = 0;  // its picture's size
};
struct Font {
    Image tex;
    int cell = 0, ascent = 0, first = 32;
    std::vector<Glyph> glyphs;
    bool Has(uint32_t code) const;
    const Glyph* Get(uint32_t code) const;
    bool Empty() const { return glyphs.empty() || tex.Empty(); }
};

struct Vertex {
    float x = 0, y = 0, u = 0, v = 0;
    uint32_t argb = 0;  // the game's D3DCOLOR: alpha, red, green, blue from the top byte
};
// four vertices as a strip: 0 1 2, 1 3 2
struct Quad {
    Vertex v[4];
    float depth = 0;  // bigger is further back
    bool textured = false;
};
struct Element {
    std::string name;
    std::vector<Quad> quads;
};
struct Panel {
    std::vector<Element> elements;
    const Element* Find(const std::string& name) const;
    bool Empty() const { return elements.empty(); }
};

struct Art {
    Font neue;        // I_NEUE: the menus' text
    Font serpentine;  // I_SERPENTINE: their headings
    Font buttons;     // I_BUTTON_ICONS: the controller's buttons, as glyphs
    Image bkg_blue;   // I_LOA_BKG_BLU: the front end's picture, in blue
    Image so_normal;  // I_SO_ICON_NORMAL: the front end's swing icon
    Image upgrade;    // I_US_STRENGTHUPGRADE: an upgrade's icon from the game's store (optional)
    Image bar_fade;   // I_BAR_FADE: the pause menu's top bar
    Panel frontend;   // LOADING_SCREEN: the front end (name entry, swing choice)
    Panel pause;      // PM_ALL: the pause menu
    Image hud;        // I_IGO_GAUGE: the HUD's texture, for its styles' previews (optional)
    bool Ready() const;
};

// reads `len` bytes at `pos` of amalga_xb.pak; false when it can't
using ReadFn = std::function<bool(uint64_t pos, void* out, uint32_t len)>;
// false (and why) when the pack can't be read or the art isn't in it
bool Load(const ReadFn& read, uint64_t size, Art& out, std::string& why);

// for the tools and the tests
bool DecodeDds(const uint8_t* data, size_t size, Image& out);
bool ParseFdf(const std::string& text, Font& out);
bool ParsePanel(const uint8_t* data, size_t size, Panel& out);

}  // namespace sw::art
