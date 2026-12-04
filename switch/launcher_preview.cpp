#include "switch/launcher_preview.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/hud_style.h"
#include "switch/art_draw.h"

namespace sw::launcher {

namespace {

#include "switch/side_previews.inc"

// LZ4 blocks (as tools/art/side_previews.py writes them): false when cut short or too long
bool Lz4(const uint8_t* src, size_t n, uint8_t* dst, size_t cap) {
    size_t i = 0, o = 0;
    while (i < n) {
        uint8_t token = src[i++];
        size_t lit = token >> 4;
        if (lit == 15)
            for (uint8_t b = 255; b == 255 && i < n;) lit += (b = src[i++]);
        if (i + lit > n || o + lit > cap) return false;
        std::memcpy(dst + o, src + i, lit);
        i += lit, o += lit;
        if (i >= n) break;
        if (i + 2 > n) return false;
        size_t off = size_t(src[i]) | size_t(src[i + 1]) << 8;
        i += 2;
        size_t len = (token & 15) + 4;
        if ((token & 15) == 15)
            for (uint8_t b = 255; b == 255 && i < n;) len += (b = src[i++]);
        if (!off || off > o || o + len > cap) return false;
        for (size_t k = 0; k < len; k++, o++) dst[o] = dst[o - off];
    }
    return o == cap;
}

// a decorated side, decoded once
const std::vector<uint32_t>& Side(int mode, bool right) {
    static std::vector<uint32_t> cache[16][2];
    std::vector<uint32_t>& out = cache[mode & 15][right];
    if (!out.empty()) return out;
    out.assign(size_t(kSidePreviewW) * kSidePreviewH, 0xFF000000u);
    for (const SidePreview& p : kSidePreviews) {
        if (p.mode != mode) continue;
        std::vector<uint8_t> raw(size_t(kSidePreviewW) * kSidePreviewH * 2);
        if (!Lz4(right ? p.right : p.left, right ? p.right_size : p.left_size, raw.data(), raw.size())) break;
        for (size_t i = 0; i < out.size(); i++) {
            uint32_t v = uint32_t(raw[2 * i]) | uint32_t(raw[2 * i + 1]) << 8;
            uint32_t r = (v >> 11) * 255 / 31, g = (v >> 5 & 63) * 255 / 63, b = (v & 31) * 255 / 31;
            out[i] = 0xFF000000u | b << 16 | g << 8 | r;
        }
    }
    return out;
}

int SidesMode(Screen s) {
    switch (s) {
        case Screen::Web: return 2;
        case Screen::Suit: return 3;
        case Screen::Tv: return 4;
        case Screen::Tv2000: return 5;
        case Screen::Comic: return 6;
        case Screen::Skyline: return 7;
        case Screen::Newspaper: return 8;
        case Screen::Interface: return 9;
        default: return 0;
    }
}

// the HUD texture in a style, made once each
const art::Image* StyledHud(const art::Image& hud, int style) {
    static art::Image cache[sm2::hud_style::kCount];
    if (hud.w != sm2::hud_style::kSize || hud.h != sm2::hud_style::kSize) return nullptr;
    style = std::clamp(style, 0, sm2::hud_style::kCount - 1);
    art::Image& img = cache[style];
    if (img.Empty()) {
        img.w = img.h = sm2::hud_style::kSize;
        img.px.resize(hud.px.size());
        sm2::hud_style::Make(style, hud.px.data(), img.px.data());
    }
    return &img;
}

// the gauge as the game draws it (its panel's places, IGO_GAUGE): the meter's bowl under it in the game's navy, the
// health over its top half, the ring, the emblem in the middle
void DrawGauge(art::Painter& p, const art::Image& tex) {
    const float k = 1.0f / 256.0f;
    p.DrawImage(tex, 50, 95.4f, 142, 141.4f, art::Argb(255, 34, 46, 96), 24 * k, 97 * k, 116 * k, 143 * k);
    p.DrawImage(tex, 50, 47.6f, 142, 93.6f, 0xFFFFFFFFu, 160 * k, 210 * k, 252 * k, 256 * k);
    p.DrawImage(tex, 44, 39, 164, 149, 0xFFFFFFFFu, 0, 146 * k, 120 * k, 1);
    p.DrawImage(tex, 64, 62, 128, 126, 0xFFFFFFFFu, 120 * k, 96 * k, 184 * k, 160 * k);
}

// the CRT filter over a part of the picture: scanlines, the grille's stripes, darker edges
void Crt(uint32_t* px, int w, int x0, int y0, int x1, int y1, bool strong, int period) {
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, hx = (x1 - x0) * 0.5f, hy = (y1 - y0) * 0.5f;
    for (int y = y0; y < y1; y++) {
        float ph = float((y - y0) % period) / float(period), band = 1.0f - std::fabs(ph * 2 - 1);
        for (int x = x0; x < x1; x++) {
            uint32_t& c = px[size_t(y) * w + x];
            float r = float(c & 255), g = float(c >> 8 & 255), b = float(c >> 16 & 255);
            float luma = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
            float scan = 1.0f - (strong ? 0.5f : 0.28f) * band * band * (1.0f - 0.45f * luma);
            float m = strong ? 0.72f : 0.86f;
            int col = (x - x0) % 3;
            float gr[3] = {col == 0 ? 1.0f : m, col == 1 ? 1.0f : m, col == 2 ? 1.0f : m};
            float ex = (x - cx) / hx, ey = (y - cy) / hy;
            float shade = 1.0f - (strong ? 0.3f : 0.16f) * std::clamp((std::sqrt(ex * ex * 0.85f + ey * ey) - 0.5f), 0.0f, 1.0f);
            float k = scan * shade * (strong ? 1.38f : 1.16f);
            r = std::min(255.0f, r * k * gr[0]), g = std::min(255.0f, g * k * gr[1]), b = std::min(255.0f, b * k * gr[2]);
            c = (c & 0xFF000000u) | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r);
        }
    }
}

// a CRT's tube: its rounded corners dark (the TV sides)
void Tube(uint32_t* px, int w, int x0, int y0, int x1, int y1, float radius, uint32_t bezel) {
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            float qx = std::max(0.0f, std::fabs(x + 0.5f - (x0 + x1) * 0.5f) - ((x1 - x0) * 0.5f - radius));
            float qy = std::max(0.0f, std::fabs(y + 0.5f - (y0 + y1) * 0.5f) - ((y1 - y0) * 0.5f - radius));
            float d = std::sqrt(qx * qx + qy * qy) - radius;
            if (d > -0.5f) {
                float t = std::clamp(d + 0.5f, 0.0f, 1.0f);
                uint32_t& c = px[size_t(y) * w + x];
                auto mix = [&](int sh) {
                    return uint32_t(float(c >> sh & 255) * (1 - t) + float(bezel >> sh & 255) * t);
                };
                c = 0xFF000000u | mix(16) << 16 | mix(8) << 8 | mix(0);
            }
        }
}

}  // namespace

void DrawPreview(const art::Art& art, const Settings& s, PreviewView view, uint32_t* px, int w, int h) {
    std::fill(px, px + size_t(w) * h, 0xFF000000u);
    const art::Image* hud = s.hud ? StyledHud(art.hud, int(s.hud_style)) : nullptr;
    if (view == PreviewView::Hud) {
        // the HUD's corner of the frame, big; behind it a part of the picture away from the game's title
        art::Painter p(px, w, h, float(w) / 320.0f, 0, 0);
        p.DrawImage(art.bkg_blue, 0, 0, 320, 180, 0xFFFFFFFFu, 0.02f, 0.5f, 0.52f, 0.875f);
        if (hud) DrawGauge(p, *hud);
        return;
    }
    const bool wide = s.screen == Screen::Wide || s.screen == Screen::WideClose;
    const bool letterbox = !wide && s.letterbox != Letterbox::Off;
    const bool close = s.screen == Screen::WideClose || (letterbox && s.letterbox == Letterbox::Close);
    const int x43 = (w - h * 4 / 3) / 2, w43 = h * 4 / 3;  // the 4:3 picture's place

    // the sides
    if (!wide) {
        const int mode = SidesMode(s.screen);
        if (s.screen == Screen::Blur) {
            std::vector<uint32_t> blur;
            art::BlurredCover(art.bkg_blue, w, h, 0.45f, blur);
            std::copy(blur.begin(), blur.end(), px);
        } else if (mode) {
            for (int side = 0; side < 2; side++) {
                const std::vector<uint32_t>& img = Side(mode, side == 1);
                const int sx0 = side ? w - x43 : 0;
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < x43; x++) {
                        int ix = std::min(kSidePreviewW - 1, x * kSidePreviewW / std::max(1, x43));
                        int iy = std::min(kSidePreviewH - 1, y * kSidePreviewH / h);
                        px[size_t(y) * w + sx0 + x] = img[size_t(iy) * kSidePreviewW + ix];
                    }
            }
        }
    }

    // the picture: the game's frame (640x480 units) where it goes; the HUD in its middle 4:3, a tenth bigger close up
    float fx0, fy0, fw, fh;  // the picture's rectangle on the preview
    if (wide) fx0 = 0, fy0 = 0, fw = float(w), fh = float(h);
    else if (letterbox) fw = float(w43), fh = fw * 9 / 16, fx0 = float(x43), fy0 = (h - fh) / 2;
    else fx0 = float(x43), fy0 = 0, fw = float(w43), fh = float(h);
    {
        art::Painter p(px, w, h, 1, 0, 0);
        // the stand-in picture: 4:3 as it is; 16:9 its middle band; close, nearer still
        float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
        if (wide || letterbox) v0 = 0.125f, v1 = 0.875f;
        if (close) u0 = 0.125f, u1 = 0.875f, v0 = 0.21875f, v1 = 0.78125f;
        p.DrawImage(art.bkg_blue, fx0, fy0, fx0 + fw, fy0 + fh, 0xFFFFFFFFu, u0, v0, u1, v1);
    }
    if (hud) {
        const float scale = fh / 480.0f * (close ? 1.1f : 1.0f);
        const float cx = fx0 + fw / 2, cy = fy0 + fh / 2;
        art::Painter p(px, w, h, scale, cx - 320 * scale, cy - 240 * scale);
        DrawGauge(p, *hud);
    }
    // the TV's tube over the whole 4:3 picture, letterboxed or not; the CRT filter over the picture
    const int tx0 = wide ? 0 : x43, tx1 = wide ? w : x43 + w43;
    if (s.crt != Crt::Off) Crt(px, w, tx0, 0, tx1, h, s.crt == Crt::Strong, std::max(2, h / 120));
    if (!wide && (s.screen == Screen::Tv || s.screen == Screen::Tv2000)) {
        const bool flat = s.screen == Screen::Tv2000;
        Tube(px, w, x43, 0, x43 + w43, h, h * (flat ? 0.018f : 0.045f), flat ? 0xFF040404u : 0xFF050607u);
    }
}

}  // namespace sw::launcher
