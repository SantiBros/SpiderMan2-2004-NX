#pragma once
// Draws the game's art (switch/game_art) on the CPU: its panels' quads and its fonts' text, in the game's 640x480
// coordinates mapped onto a picture of any size. For the pre-launch menu (switch/launcher).
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "switch/game_art.h"

namespace sw::art {

// ARGB as the game's vertices have it
constexpr uint32_t Argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b) { return a << 24 | r << 16 | g << 8 | b; }

class Painter {
public:
    // px: RGBA8 with red in the low byte, w x h; the game's (x, y) lands at (ox + x * scale, oy + y * scale)
    Painter(uint32_t* px, int w, int h, float scale, float ox, float oy) : px_(px), w_(w), h_(h), s_(scale), ox_(ox), oy_(oy) {}

    // a panel's quad, moved by dx, dy (game units) and its colours times tint (ARGB)
    void DrawQuad(const Quad& q, const Image* tex, float dx = 0, float dy = 0, uint32_t tint = 0xFFFFFFFFu);
    // an element's quads; false when the panel has no such element
    bool DrawElement(const Panel& p, const std::string& name, const Image* tex = nullptr, float dx = 0, float dy = 0,
                     uint32_t tint = 0xFFFFFFFFu);
    // elements back to front, as the game sorts them (bigger depth first)
    void DrawElements(const Panel& p, const std::vector<std::string>& names,
                      const std::function<const Image*(const std::string&)>& texture);
    // a rectangle in game units, filled or with a picture
    void Fill(float x0, float y0, float x1, float y1, uint32_t argb);
    void DrawImage(const Image& img, float x0, float y0, float x1, float y1, uint32_t tint = 0xFFFFFFFFu,
                   float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
    // text in the font's code page (Latin-1) with its cell's top left at x, y; returns its width (game units)
    float Text(const Font& f, float x, float y, const std::string& latin1, uint32_t argb, float size = 1,
               float spacing = 0);
    // with a dark edge around it, as the game's headings
    float TextOutlined(const Font& f, float x, float y, const std::string& latin1, uint32_t argb, uint32_t edge,
                       float size = 1, float spacing = 0);

    float Scale() const { return s_; }

private:
    struct V {
        float x, y, u, v, r, g, b, a;
    };
    void Triangle(const V& a, const V& b, const V& c, const Image* tex);
    V Map(const Vertex& v, float dx, float dy, uint32_t tint) const;

    uint32_t* px_;
    int w_, h_;
    float s_, ox_, oy_;
};

float TextWidth(const Font& f, const std::string& latin1, float size = 1, float spacing = 0);
// UTF-8 to the fonts' Latin-1, in capitals as the game's menus are written; a letter the font lacks is given without
// its accent
std::string Latin1Upper(const std::string& utf8, const Font* f = nullptr);
// a picture made to cover w x h, blurred and darkened by `dim` (0 black, 1 as it is): the screen's sides
void BlurredCover(const Image& src, int w, int h, float dim, std::vector<uint32_t>& out);
// halves a picture (2x2 boxes): for drawing at twice the size and smoothing the edges
void Halve(const uint32_t* src, int w, int h, uint32_t* dst, int dst_stride);

}  // namespace sw::art
