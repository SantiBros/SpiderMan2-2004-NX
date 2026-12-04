#include "game/hud_style.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#if !defined(HUD_STYLE_STANDALONE)
#include "core/log.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#endif

namespace sm2::hud_style {

namespace {

// ---- the picture, in floats: straight (not premultiplied) colour and alpha, 0..1 ----

struct Px {
    float r = 0, g = 0, b = 0, a = 0;
};
struct Img {
    std::vector<Px> p = std::vector<Px>(size_t(kSize) * kSize);
    Px& at(int x, int y) { return p[size_t(y) * kSize + size_t(x)]; }
    const Px& at(int x, int y) const { return p[size_t(y) * kSize + size_t(x)]; }
};

Img FromRgba(const uint32_t* in) {
    Img m;
    for (size_t i = 0; i < m.p.size(); i++) {
        uint32_t v = in[i];
        m.p[i] = {float(v & 255) / 255.0f, float(v >> 8 & 255) / 255.0f, float(v >> 16 & 255) / 255.0f, float(v >> 24) / 255.0f};
    }
    return m;
}
void ToRgba(const Img& m, uint32_t* out) {
    auto q = [](float f) { return uint32_t(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
    for (size_t i = 0; i < m.p.size(); i++) {
        const Px& c = m.p[i];
        out[i] = c.a <= 0.0f ? 0 : q(c.r) | q(c.g) << 8 | q(c.b) << 16 | q(c.a) << 24;
    }
}

float Lum(const Px& c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
Px Mix(const Px& a, const Px& b, float t) { return {Mix(a.r, b.r, t), Mix(a.g, b.g, t), Mix(a.b, b.b, t), Mix(a.a, b.a, t)}; }
float Smooth(float e0, float e1, float x) {
    float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
Px Rgb(int r, int g, int b, float a = 1.0f) { return {r / 255.0f, g / 255.0f, b / 255.0f, a}; }

// c over d
void Over(Px& d, Px c) {
    if (c.a <= 0.0f) return;
    float a = c.a + d.a * (1.0f - c.a);
    if (a <= 0.0f) {
        d = {};
        return;
    }
    d.r = (c.r * c.a + d.r * d.a * (1.0f - c.a)) / a;
    d.g = (c.g * c.a + d.g * d.a * (1.0f - c.a)) / a;
    d.b = (c.b * c.a + d.b * d.a * (1.0f - c.a)) / a;
    d.a = a;
}

// bilinear, in premultiplied colour; outside the picture is clear
Px Sample(const Img& m, float x, float y) {
    x -= 0.5f;
    y -= 0.5f;
    int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    float fx = x - float(x0), fy = y - float(y0);
    float r = 0, g = 0, b = 0, a = 0;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            int xi = x0 + i, yj = y0 + j;
            if (xi < 0 || yj < 0 || xi >= kSize || yj >= kSize) continue;
            float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
            const Px& c = m.at(xi, yj);
            r += c.r * c.a * w;
            g += c.g * c.a * w;
            b += c.b * c.a * w;
            a += c.a * w;
        }
    if (a <= 1e-5f) return {};
    return {r / a, g / a, b / a, a};
}

struct Rect {
    int x0, y0, x1, y1;  // [x0, x1) x [y0, y1)
};
void Clear(Img& m, Rect r) {
    for (int y = std::max(0, r.y0); y < std::min(kSize, r.y1); y++)
        for (int x = std::max(0, r.x0); x < std::min(kSize, r.x1); x++) m.at(x, y) = {};
}

// a shape's signed distance in pixels (negative inside) painted over the picture in r, antialiased over a pixel
template <class Sdf, class Colour>
void Paint(Img& m, Rect r, Sdf sdf, Colour colour) {
    for (int y = std::max(0, r.y0); y < std::min(kSize, r.y1); y++)
        for (int x = std::max(0, r.x0); x < std::min(kSize, r.x1); x++) {
            float px = float(x) + 0.5f, py = float(y) + 0.5f;
            float cov = std::clamp(0.5f - sdf(px, py), 0.0f, 1.0f);
            if (cov <= 0.0f) continue;
            Px c = colour(px, py);
            c.a *= cov;
            Over(m.at(x, y), c);
        }
}

float Circle(float x, float y, float cx, float cy, float r) { return std::hypot(x - cx, y - cy) - r; }
// a ring between radii r0 and r1, from angle a0 to a1 (degrees, 0 to the right, 90 down), square ends
float ArcSdf(float x, float y, float cx, float cy, float r0, float r1, float a0, float a1) {
    float dx = x - cx, dy = y - cy, r = std::hypot(dx, dy);
    float d = std::fabs(r - (r0 + r1) * 0.5f) - (r1 - r0) * 0.5f;
    float a = std::atan2(dy, dx) * 57.29578f, mid = (a0 + a1) * 0.5f, half = (a1 - a0) * 0.5f;
    float off = std::fmod(a - mid + 540.0f, 360.0f) - 180.0f;  // -180..180 from the middle
    float da = (std::fabs(off) - half) / 57.29578f * std::max(r, 1.0f);
    return std::max(d, da);
}
// a convex polygon's signed distance (its points clockwise on screen, y down)
float Poly(float x, float y, const float (*pts)[2], int n) {
    float d = -1e9f;
    for (int i = 0; i < n; i++) {
        const float* a = pts[i];
        const float* b = pts[(i + 1) % n];
        float ex = b[0] - a[0], ey = b[1] - a[1], len = std::hypot(ex, ey);
        // the outward normal of a clockwise (y down) polygon's edge
        float nx = ey / len, ny = -ex / len;
        d = std::max(d, (x - a[0]) * nx + (y - a[1]) * ny);
    }
    return d;
}

// ---- where the texture's parts are (measured on the game's own) ----

constexpr Rect kWhiteArc{22, 95, 118, 145};   // the meter's crescent, a bowl, thin at its left end
constexpr Rect kYellowArc{205, 72, 234, 156};
constexpr Rect kEmblem{124, 100, 180, 156};    // the gauge's spider emblem, drawn in the ring's middle
constexpr float kEmblemX = 152, kEmblemY = 128, kEmblemR = 26;
constexpr Rect kRing{0, 146, 118, 256};        // the gauge's frame
constexpr float kDiscX = 52, kDiscY = 201, kDiscR = 26;  // the dark disc in its middle (the emblem's place)
constexpr float kRingX = 58, kRingY = 200;      // its outer ring's middle
constexpr Rect kRedArc{158, 208, 256, 256};    // the health crescent: the white one upside down, 136 right
constexpr float kMaskX = 61, kMaskY = 76, kMaskR = 18;  // the icons' row: the mask

// the meter's crescent in the white one's place: an outer circle with an ellipse cut out of it (to its left: thin at
// the left end, thick at the right), the top cut flat
float Ellipse(float x, float y, float cx, float cy, float rx, float ry) {
    return (std::hypot((x - cx) / rx, (y - cy) / ry) - 1.0f) * std::min(rx, ry);
}
float Crescent(float x, float y, float inner_x, float inner_y, float inner_rx, float inner_ry) {
    return std::max({Circle(x, y, 70.0f, 95.6f, 46.6f), -Ellipse(x, y, inner_x, inner_y, inner_rx, inner_ry), 97.0f - y});
}
// the game's own, and a thicker one
float GameCrescent(float x, float y) { return Crescent(x, y, 59.5f, 97.0f, 30.5f, 28.0f); }
float ThickCrescent(float x, float y) { return Crescent(x, y, 60.0f, 97.0f, 26.0f, 19.0f); }
// the health crescent's pixel in the white one's frame (flipped upside down)
void ToWhiteFrame(float x, float y, float& wx, float& wy) {
    wx = x - 136.0f;
    wy = 352.0f - y;
}

// the region's own pixels recoloured from their brightness
template <class Palette>
void Recolour(Img& m, Rect r, Palette pal) {
    for (int y = std::max(0, r.y0); y < std::min(kSize, r.y1); y++)
        for (int x = std::max(0, r.x0); x < std::min(kSize, r.x1); x++) {
            Px& c = m.at(x, y);
            if (c.a <= 0.0f) continue;
            Px n = pal(Lum(c), c);
            c.r = n.r, c.g = n.g, c.b = n.b;
        }
}

// a round part of the original (centre sx, sy, radius sr) into an ellipse (centre cx, cy, radii rx, ry); tint
// changes the copied colours
template <class Tint>
void CopyRound(Img& m, const Img& src, float sx, float sy, float sr, float cx, float cy, float rx, float ry, Tint tint) {
    Rect r{int(cx - rx) - 2, int(cy - ry) - 2, int(cx + rx) + 3, int(cy + ry) + 3};
    Paint(
        m, r,
        [&](float x, float y) {
            float ux = (x - cx) / rx, uy = (y - cy) / ry;
            return (std::hypot(ux, uy) - 1.0f) * std::min(rx, ry);
        },
        [&](float x, float y) {
            Px c = Sample(src, sx + (x - cx) / rx * sr, sy + (y - cy) / ry * sr);
            return tint(c, (x - cx) / rx, (y - cy) / ry);
        });
}
Px NoTint(Px c, float, float) { return c; }
// the 2002 game's mask: the red's right half blue, as the suit's
Px Blue2002(Px c, float ux, float) {
    float red = std::clamp((c.r - std::max(c.g, c.b)) * 3.0f, 0.0f, 1.0f);
    float side = Smooth(-0.08f, 0.08f, ux);
    float l = Lum(c) * 2.4f;
    Px blue{0.10f * l + 0.04f, 0.22f * l + 0.06f, 0.78f * l + 0.10f, c.a};
    return Mix(c, blue, red * side);
}

// sharper: the colour pushed from its 3x3 blur, where it is opaque
void Sharpen(Img& m, Rect r, float amount) {
    Img src = m;
    for (int y = std::max(1, r.y0); y < std::min(kSize - 1, r.y1); y++)
        for (int x = std::max(1, r.x0); x < std::min(kSize - 1, r.x1); x++) {
            Px& c = m.at(x, y);
            if (c.a < 0.5f) continue;
            float br = 0, bg = 0, bb = 0, w = 0;
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) {
                    const Px& s = src.at(x + i, y + j);
                    float k = (i ? 1.0f : 2.0f) * (j ? 1.0f : 2.0f) * s.a;
                    br += s.r * k, bg += s.g * k, bb += s.b * k, w += k;
                }
            if (w <= 0) continue;
            c.r = std::clamp(c.r + amount * (c.r - br / w), 0.0f, 1.0f);
            c.g = std::clamp(c.g + amount * (c.g - bg / w), 0.0f, 1.0f);
            c.b = std::clamp(c.b + amount * (c.b - bb / w), 0.0f, 1.0f);
        }
}

// the crescents drawn again, clean: their shape from the measured circles, smooth colours down their width
void CleanCrescents(Img& m, Px white_top, Px white_bottom, Px red_top, Px red_bottom) {
    Clear(m, kWhiteArc);
    Paint(m, kWhiteArc, [](float x, float y) { return GameCrescent(x, y); },
          [&](float, float y) { return Mix(white_top, white_bottom, Smooth(97.0f, 143.0f, y)); });
    Clear(m, kRedArc);
    Paint(
        m, kRedArc,
        [](float x, float y) {
            float wx, wy;
            ToWhiteFrame(x, y, wx, wy);
            return GameCrescent(wx, wy);
        },
        [&](float, float y) { return Mix(red_top, red_bottom, Smooth(210.0f, 256.0f, y)); });
}

// ---- the styles ----

void Game2002(Img& m, const Img& o) {
    // the meter: a flat white bar, its right end cut slanting
    Clear(m, kWhiteArc);
    static const float bar[4][2] = {{50, 96}, {108, 96}, {103, 101}, {50, 101}};
    Paint(m, kWhiteArc, [](float x, float y) { return Poly(x, y, bar, 4); },
          [](float, float y) { return Mix(Rgb(255, 255, 255), Rgb(214, 214, 220), Smooth(96, 101, y)); });
    Clear(m, kYellowArc);
    Clear(m, kEmblem);
    // the ring: a portrait (the game's mask, its right half blue), a web-line bar beside it
    Clear(m, kRing);
    CopyRound(m, o, kMaskX, kMaskY, kMaskR - 0.5f, 21, 192, 17.5f, 27.5f, Blue2002);
    static const float track[4][2] = {{38, 186}, {116, 186}, {108, 206}, {38, 206}};
    Paint(m, Rect{36, 184, 118, 208}, [](float x, float y) { return Poly(x, y, track, 4); },
          [](float x, float y) {
              // a dark bar crossed by thin slanting lines, a lighter edge above and below
              float hatch = std::fabs(std::fmod(x + (206.0f - y) * 0.9f, 6.0f) - 3.0f);
              float lines = 1.0f - Smooth(0.5f, 1.3f, hatch);
              float edge = std::max(1.0f - Smooth(186.5f, 188.5f, y), Smooth(203.5f, 205.5f, y));
              Px c = Mix(Rgb(36, 38, 44, 0.92f), Rgb(120, 124, 132, 0.95f), std::max(lines * 0.8f, edge));
              return c;
          });
    // health: flat red, as the 2002 game's bar, with a dark edge. Its shape stays the game's: the game draws its
    // health over that shape only (a bar elsewhere in the texture would not be seen)
    Clear(m, kRedArc);
    Paint(
        m, kRedArc,
        [](float x, float y) {
            float wx, wy;
            ToWhiteFrame(x, y, wx, wy);
            return GameCrescent(wx, wy);
        },
        [](float x, float y) {
            float wx, wy;
            ToWhiteFrame(x, y, wx, wy);
            float edge = Smooth(-2.2f, -0.8f, GameCrescent(wx, wy));
            return Mix(Rgb(220, 26, 22), Rgb(96, 8, 8), edge);
        });
}

void Style2002(Img& m, const Img& o) {
    // a thicker white crescent
    Clear(m, kWhiteArc);
    Paint(m, kWhiteArc, [](float x, float y) { return ThickCrescent(x, y); },
          [](float, float y) { return Mix(Rgb(255, 255, 255), Rgb(226, 226, 232), Smooth(97, 143, y)); });
    // the yellow arc as it is, brighter
    Recolour(m, kYellowArc, [](float l, const Px&) { return Mix(Rgb(200, 160, 20), Rgb(255, 222, 60), Smooth(0.2f, 0.7f, l)); });
    // the ring dark grey, the mask in its middle
    Recolour(m, kRing, [](float l, const Px&) {
        float v = std::clamp(0.10f + l * 0.95f, 0.0f, 0.62f);
        return Px{v, v, v * 1.03f, 1};
    });
    CopyRound(m, o, kMaskX, kMaskY, kMaskR - 0.5f, kDiscX, kDiscY, 21.0f, 25.0f, Blue2002);
    Clear(m, kEmblem);
    // a thicker, darker red crescent
    Clear(m, kRedArc);
    Paint(
        m, kRedArc,
        [](float x, float y) {
            float wx, wy;
            ToWhiteFrame(x, y, wx, wy);
            return ThickCrescent(wx, wy);
        },
        [](float, float y) { return Mix(Rgb(176, 8, 8), Rgb(128, 4, 4), Smooth(210, 256, y)); });
}

void Psp2004(Img& m, const Img& o) {
    // a thin white quarter arc
    Clear(m, kWhiteArc);
    Paint(m, kWhiteArc, [](float x, float y) { return ArcSdf(x, y, 62, 100, 32, 40, 2, 98); },
          [](float, float) { return Rgb(250, 250, 250); });
    Clear(m, kEmblem);
    // the mask big, in a thin dark ring
    Clear(m, kRing);
    Paint(m, kRing, [](float x, float y) { return ArcSdf(x, y, 54, 201, 37, 41, 95, 395); },
          [](float, float) { return Rgb(34, 34, 40, 0.9f); });
    CopyRound(m, o, kMaskX, kMaskY, kMaskR - 0.5f, 52, 201, 27.0f, 32.0f, NoTint);
    // health: a thick green quarter arc
    Clear(m, kRedArc);
    Paint(m, kRedArc, [](float x, float y) { return ArcSdf(x, y, 198, 254, 30, 43, -92, 2); },
          [](float x, float y) {
              float r = std::hypot(x - 198, y - 254);
              return Mix(Rgb(40, 200, 40), Rgb(90, 245, 80), Smooth(30, 43, r));
          });
}

void PspStyle2004(Img& m, const Img& o) {
    // the mask in the ring's middle
    CopyRound(m, o, kMaskX, kMaskY, kMaskR - 0.5f, kDiscX, kDiscY, 24.0f, 26.0f, NoTint);
    Clear(m, kEmblem);
    // health green
    Recolour(m, kRedArc, [](float l, const Px&) { return Mix(Rgb(22, 120, 30), Rgb(70, 214, 64), Smooth(0.05f, 0.42f, l)); });
}

void E3(Img& m, const Img& o) {
    // the ring silver, light blue in its shadows, the emblem in its middle
    Recolour(m, kRing, [](float l, const Px&) {
        float t = Smooth(0.05f, 0.45f, l);
        return Mix(Rgb(70, 86, 112), Rgb(236, 242, 250), t);
    });
    CopyRound(m, o, kEmblemX, kEmblemY, kEmblemR, kDiscX, kDiscY, 25.5f, 25.5f, NoTint);
    Clear(m, kEmblem);
    // a yellow arc inside the ring's left
    Paint(m, kRing, [](float x, float y) { return ArcSdf(x, y, kDiscX, kDiscY, 29.5f, 33.0f, 118, 242); },
          [](float, float) { return Rgb(240, 206, 40); });
    // health salmon red
    Recolour(m, kRedArc, [](float l, const Px&) { return Mix(Rgb(196, 76, 66), Rgb(246, 128, 110), Smooth(0.05f, 0.40f, l)); });
}

void Hd(Img& m, bool alt) {
    CleanCrescents(m, Rgb(255, 255, 255), Rgb(222, 224, 230), Rgb(214, 48, 44), Rgb(150, 22, 22));
    Recolour(m, kYellowArc, [](float l, const Px&) { return Mix(Rgb(176, 140, 20), Rgb(250, 216, 64), Smooth(0.15f, 0.65f, l)); });
    if (alt) {
        // the ring red: dark red metal, light on its edges
        Recolour(m, kRing, [](float l, const Px& c) {
            if (std::max({c.r, c.g, c.b}) < 0.09f) return c;  // the dark disc stays
            return Mix(Rgb(70, 10, 12), Rgb(255, 150, 140), Smooth(0.08f, 0.55f, l));
        });
    } else {
        // more contrast in the ring's metal
        Recolour(m, kRing, [](float l, const Px& c) {
            if (std::max({c.r, c.g, c.b}) < 0.09f) return c;
            float t = Smooth(0.06f, 0.50f, l);
            return Mix(Rgb(36, 46, 66), Rgb(214, 226, 246), t);
        });
    }
    Sharpen(m, kRing, 0.9f);
    Sharpen(m, kEmblem, 0.8f);
    Sharpen(m, Rect{0, 52, 200, 100}, 0.6f);  // the icons
}

}  // namespace

void Make(int style, const uint32_t* original, uint32_t* out) {
    if (style <= kOriginal || style >= kCount) {
        std::memcpy(out, original, sizeof(uint32_t) * kSize * kSize);
        return;
    }
    const Img o = FromRgba(original);
    Img m = o;
    switch (style) {
        case kGame2002: Game2002(m, o); break;
        case kStyle2002: Style2002(m, o); break;
        case kPsp2004: Psp2004(m, o); break;
        case kPspStyle2004: PspStyle2004(m, o); break;
        case kE3: E3(m, o); break;
        case kHd: Hd(m, false); break;
        case kHdAlt: Hd(m, true); break;
        default: break;
    }
    ToRgba(m, out);
}

// ---- DXT3 ----

namespace {
uint32_t From565(uint16_t c) {
    uint32_t r = (c >> 11 & 31) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    return r | g << 8 | b << 16;
}
void Palette(uint16_t c0, uint16_t c1, int pal[4][3]) {
    uint32_t a = From565(c0), b = From565(c1);
    for (int k = 0; k < 3; k++) {
        int x = int(a >> (8 * k) & 255), y = int(b >> (8 * k) & 255);
        pal[0][k] = x;
        pal[1][k] = y;
        pal[2][k] = (2 * x + y) / 3;
        pal[3][k] = (x + 2 * y) / 3;
    }
}
uint16_t To565(float r, float g, float b) {
    auto q = [](float v, int n) { return uint16_t(std::clamp(int(v * float(n) / 255.0f + 0.5f), 0, n)); };
    return uint16_t(q(r, 31) << 11 | q(g, 63) << 5 | q(b, 31));
}
}  // namespace

void DecodeDxt3(const uint8_t* src, int w, int h, uint32_t* rgba) {
    for (int by = 0; by < h / 4; by++)
        for (int bx = 0; bx < w / 4; bx++) {
            const uint8_t* blk = src + (size_t(by) * (w / 4) + size_t(bx)) * 16;
            uint16_t c0 = uint16_t(blk[8] | blk[9] << 8), c1 = uint16_t(blk[10] | blk[11] << 8);
            uint32_t idx = uint32_t(blk[12]) | uint32_t(blk[13]) << 8 | uint32_t(blk[14]) << 16 | uint32_t(blk[15]) << 24;
            int pal[4][3];
            Palette(c0, c1, pal);
            for (int i = 0; i < 16; i++) {
                uint32_t a4 = blk[i / 2] >> (4 * (i & 1)) & 15;
                int k = int(idx >> (2 * i) & 3);
                rgba[size_t(by * 4 + i / 4) * size_t(w) + size_t(bx * 4 + i % 4)] =
                    uint32_t(pal[k][0]) | uint32_t(pal[k][1]) << 8 | uint32_t(pal[k][2]) << 16 | (a4 * 17) << 24;
            }
        }
}

void EncodeDxt3(const uint32_t* rgba, int w, int h, uint8_t* dst) {
    for (int by = 0; by < h / 4; by++)
        for (int bx = 0; bx < w / 4; bx++) {
            uint8_t* blk = dst + (size_t(by) * (w / 4) + size_t(bx)) * 16;
            float col[16][3], wt[16];
            float sum_w = 0, mean[3] = {0, 0, 0};
            for (int i = 0; i < 16; i++) {
                uint32_t v = rgba[size_t(by * 4 + i / 4) * size_t(w) + size_t(bx * 4 + i % 4)];
                uint32_t a = v >> 24;
                // the alpha's 4 bits, rounded
                uint32_t a4 = (a * 15 + 127) / 255;
                if (i & 1) blk[i / 2] = uint8_t(blk[i / 2] | a4 << 4);
                else blk[i / 2] = uint8_t(a4);
                for (int k = 0; k < 3; k++) col[i][k] = float(v >> (8 * k) & 255);
                // the colour matters where it is seen
                wt[i] = a4 ? float(a4) / 15.0f + 0.05f : 0.0f;
                sum_w += wt[i];
                for (int k = 0; k < 3; k++) mean[k] += col[i][k] * wt[i];
            }
            uint16_t c0 = 0, c1 = 0;
            uint32_t idx = 0;
            if (sum_w > 0) {
                for (float& v : mean) v /= sum_w;
                // the colours' main direction (power iteration on their covariance)
                float cov[6] = {};
                for (int i = 0; i < 16; i++) {
                    float d[3] = {col[i][0] - mean[0], col[i][1] - mean[1], col[i][2] - mean[2]};
                    cov[0] += d[0] * d[0] * wt[i], cov[1] += d[0] * d[1] * wt[i], cov[2] += d[0] * d[2] * wt[i];
                    cov[3] += d[1] * d[1] * wt[i], cov[4] += d[1] * d[2] * wt[i], cov[5] += d[2] * d[2] * wt[i];
                }
                float ax[3] = {1, 1, 1};
                for (int it = 0; it < 8; it++) {
                    float n[3] = {cov[0] * ax[0] + cov[1] * ax[1] + cov[2] * ax[2], cov[1] * ax[0] + cov[3] * ax[1] + cov[4] * ax[2],
                                  cov[2] * ax[0] + cov[4] * ax[1] + cov[5] * ax[2]};
                    float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    if (len < 1e-6f) break;
                    for (int k = 0; k < 3; k++) ax[k] = n[k] / len;
                }
                float lo = 1e9f, hi = -1e9f;
                for (int i = 0; i < 16; i++) {
                    if (wt[i] <= 0) continue;
                    float t = (col[i][0] - mean[0]) * ax[0] + (col[i][1] - mean[1]) * ax[1] + (col[i][2] - mean[2]) * ax[2];
                    lo = std::min(lo, t), hi = std::max(hi, t);
                }
                float e0[3], e1[3];
                for (int k = 0; k < 3; k++) e0[k] = mean[k] + ax[k] * hi, e1[k] = mean[k] + ax[k] * lo;
                // two tries: the ends, then the ends fitted to the chosen indices (least squares)
                uint32_t best_err = ~0u;
                for (int pass = 0; pass < 2; pass++) {
                    uint16_t a = To565(e0[0], e0[1], e0[2]), b = To565(e1[0], e1[1], e1[2]);
                    // c0 > c1: four colours (the RGB of DXT3 is always decoded so, made so for any decoder)
                    if (a < b) std::swap(a, b);
                    int pal[4][3];
                    Palette(a, b, pal);
                    uint32_t ix = 0, err = 0;
                    int pick[16];
                    for (int i = 0; i < 16; i++) {
                        int bestk = 0;
                        float bd = 1e18f;
                        for (int k = 0; k < (a == b ? 1 : 4); k++) {
                            float dr = col[i][0] - pal[k][0], dg = col[i][1] - pal[k][1], db = col[i][2] - pal[k][2];
                            float d = dr * dr * 0.3f + dg * dg * 0.59f + db * db * 0.11f;
                            if (d < bd) bd = d, bestk = k;
                        }
                        pick[i] = bestk;
                        ix |= uint32_t(bestk) << (2 * i);
                        err += uint32_t(bd * wt[i]);
                    }
                    if (err < best_err) best_err = err, c0 = a, c1 = b, idx = ix;
                    if (pass == 1 || a == b) break;
                    // least squares for the two ends from the weights the indices give
                    static const float kT[4] = {0, 1, 1.0f / 3, 2.0f / 3};  // the share of c1 in each
                    float aa = 0, ab = 0, bb = 0, ax_[3] = {}, bx_[3] = {};
                    for (int i = 0; i < 16; i++) {
                        if (wt[i] <= 0) continue;
                        float t = kT[pick[i]], s = 1 - t;
                        aa += s * s * wt[i], ab += s * t * wt[i], bb += t * t * wt[i];
                        for (int k = 0; k < 3; k++) ax_[k] += s * col[i][k] * wt[i], bx_[k] += t * col[i][k] * wt[i];
                    }
                    float det = aa * bb - ab * ab;
                    if (std::fabs(det) < 1e-6f) break;
                    for (int k = 0; k < 3; k++) {
                        e0[k] = std::clamp((ax_[k] * bb - bx_[k] * ab) / det, 0.0f, 255.0f);
                        e1[k] = std::clamp((bx_[k] * aa - ax_[k] * ab) / det, 0.0f, 255.0f);
                    }
                }
            }
            blk[8] = uint8_t(c0), blk[9] = uint8_t(c0 >> 8), blk[10] = uint8_t(c1), blk[11] = uint8_t(c1 >> 8);
            blk[12] = uint8_t(idx), blk[13] = uint8_t(idx >> 8), blk[14] = uint8_t(idx >> 16), blk[15] = uint8_t(idx >> 24);
        }
}

// ---- the texture in the game's memory ----

namespace {
// FNV-1a, 64 bits
uint64_t Fnv(const uint8_t* p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}
constexpr uint64_t kHash = 0x0175932cd578ae54ull;  // the game's I_IGO_GAUGE, its 65536 bytes of blocks
// 8 bytes found only there: the colours of a block of the emblem, at this offset (8 past a 16 byte block)
constexpr uint32_t kSigOffset = 33384;
constexpr uint64_t kSig = 0xaa2aeaea9186a186ull;
}  // namespace

bool IsGameTexture(const uint8_t* dxt3, uint32_t size) { return size == kTextureBytes && Fnv(dxt3, size) == kHash; }

#if !defined(HUD_STYLE_STANDALONE)
namespace {

std::atomic<int> g_style{kOriginal};
int g_applied = -1;        // the style written in (-1 none)
uint32_t g_va = 0;         // where the texture is (0: not found)
uint32_t g_scan = 0x80000000u;  // the next address the search looks at
uint32_t g_frames = 0;
std::vector<uint8_t> g_original;  // the game's own blocks, kept to put back
std::vector<uint8_t> g_styled;    // the current style's blocks
int g_styled_for = -1;

// contiguous memory, where the game's textures are
constexpr uint32_t kFrom = 0x80000000u, kTo = 0x84000000u;
constexpr uint32_t kSlice = 2u << 20;  // searched a frame (64 MB in 32 frames, about a second)

bool Committed(uint32_t va, uint32_t len) {
    for (uint32_t p = va & ~4095u; p < va + len; p += 4096)
        if (!mem::IsCommitted(p)) return false;
    return true;
}
uint8_t* At(uint32_t va) { return static_cast<uint8_t*>(kernel::HostPtr(va)); }

// the search, a slice of memory a frame: 8 bytes at every 16 (8 past a block's start) compared
bool Search() {
    if (g_scan < kFrom || g_scan >= kTo) g_scan = kFrom;
    const uint32_t end = uint32_t(std::min<uint64_t>(uint64_t(g_scan) + kSlice, kTo));
    for (uint32_t page = g_scan; page < end; page += 4096) {
        if (!mem::IsCommitted(page)) continue;
        const uint8_t* p = At(page);
        for (uint32_t o = 8; o < 4096; o += 16) {
            uint64_t v;
            std::memcpy(&v, p + o, 8);
            if (v != kSig) continue;
            uint32_t q = page + o;
            if (q < kFrom + kSigOffset) continue;
            uint32_t base = q - kSigOffset;
            if (!Committed(base, kTextureBytes) || !IsGameTexture(At(base), kTextureBytes)) continue;
            g_va = base;
            g_scan = kFrom;
            return true;
        }
    }
    g_scan = end >= kTo ? kFrom : end;
    return false;
}

void Write(const std::vector<uint8_t>& blocks) {
    std::memcpy(At(g_va), blocks.data(), kTextureBytes);
    gpu::MarkDataDirty(g_va);
}

const std::vector<uint8_t>& Styled(int style) {
    if (g_styled_for != style) {
        std::vector<uint32_t> rgba(size_t(kSize) * kSize), out(rgba.size());
        DecodeDxt3(g_original.data(), kSize, kSize, rgba.data());
        Make(style, rgba.data(), out.data());
        g_styled.assign(kTextureBytes, 0);
        EncodeDxt3(out.data(), kSize, kSize, g_styled.data());
        g_styled_for = style;
    }
    return g_styled;
}

}  // namespace

void Set(int style) { g_style.store(std::clamp(style, 0, kCount - 1), std::memory_order_relaxed); }
int Current() { return g_style.load(std::memory_order_relaxed); }
bool Found() { return g_va != 0; }

void Tick() {
    // the game reads its pad on more than one thread: one at a time here
    static std::mutex lock;
    std::unique_lock<std::mutex> hold(lock, std::try_to_lock);
    if (!hold.owns_lock()) return;
    static const bool env_once = [] {
        if (const char* e = std::getenv("XBE_HUD_STYLE")) Set(std::atoi(e));
        return true;
    }();
    (void)env_once;
    g_frames++;
#if !defined(__SWITCH__)
    // the tests: XBE_HUD_STYLE_CYCLE=N each style in turn for N frames, once the texture is found
    static const long cycle = [] {
        const char* e = std::getenv("XBE_HUD_STYLE_CYCLE");
        return e ? std::atol(e) : 0L;
    }();
    static uint32_t found_at = 0;
    // a file "hud_style" holding a style's number sets it (for pictures of each)
    if ((g_frames & 15) == 0) {
        if (FILE* f = std::fopen("hud_style", "rb")) {
            int n = 0;
            if (std::fscanf(f, "%d", &n) != 1) n = 0;
            std::fclose(f);
            std::remove("hud_style");
            Set(n);
        }
    }
    if (cycle > 0) {
        if (!g_va) Set(1);
        else {
            if (!found_at) found_at = g_frames;
            Set(int((g_frames - found_at) / uint32_t(cycle)) % kCount);
        }
    }
#endif
    const int want = Current();
    if (!g_va) {
        // nothing to look for while the game's own is wanted
        if (want == kOriginal) return;
        if (!Search()) return;
        g_original.assign(At(g_va), At(g_va) + kTextureBytes);
        g_applied = kOriginal;
        LOGI("hud style: the HUD texture at %08X", g_va);
    }
    // still there? a few blocks compared every half second: the game's own back (loaded again) is styled again;
    // something else means it went away
    if (g_frames % 15 == 0) {
        const uint8_t* p = At(g_va);
        const std::vector<uint8_t>& now = g_applied == kOriginal ? g_original : g_styled;
        bool same = Committed(g_va, kTextureBytes) && std::memcmp(p + kSigOffset - 8, now.data() + kSigOffset - 8, 16) == 0 &&
                    std::memcmp(p, now.data(), 64) == 0 && std::memcmp(p + kTextureBytes - 64, now.data() + kTextureBytes - 64, 64) == 0;
        if (!same) {
            bool original = Committed(g_va, kTextureBytes) && IsGameTexture(p, kTextureBytes);
            if (original) {
                g_applied = kOriginal;
            } else {
                LOGI("hud style: the HUD texture left %08X, looked for again", g_va);
                g_va = 0;
                g_applied = -1;
                return;
            }
        }
    }
    if (want != g_applied) {
        Write(want == kOriginal ? g_original : Styled(want));
        g_applied = want;
        LOGI("hud style: style %d", want);
    }
}
#endif

}  // namespace sm2::hud_style
