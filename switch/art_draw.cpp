#include "switch/art_draw.h"

#include <algorithm>
#include <cmath>

namespace sw::art {

namespace {

inline uint32_t Sample(const Image& t, float u, float v, float (&out)[4]) {
    // bilinear, clamped at the edges
    float fx = std::clamp(u * t.w - 0.5f, 0.0f, float(t.w - 1)), fy = std::clamp(v * t.h - 0.5f, 0.0f, float(t.h - 1));
    int x0 = int(fx), y0 = int(fy);
    int x1 = std::min(x0 + 1, t.w - 1), y1 = std::min(y0 + 1, t.h - 1);
    float ax = fx - x0, ay = fy - y0;
    const uint32_t c00 = t.px[size_t(y0) * t.w + x0], c10 = t.px[size_t(y0) * t.w + x1];
    const uint32_t c01 = t.px[size_t(y1) * t.w + x0], c11 = t.px[size_t(y1) * t.w + x1];
    for (int k = 0; k < 4; k++) {
        float a = float(c00 >> (8 * k) & 255), b = float(c10 >> (8 * k) & 255);
        float c = float(c01 >> (8 * k) & 255), d = float(c11 >> (8 * k) & 255);
        out[k] = ((a + (b - a) * ax) * (1 - ay) + (c + (d - c) * ax) * ay) * (1.0f / 255.0f);
    }
    return 0;
}

uint32_t Mul(uint32_t a, uint32_t b) {
    uint32_t out = 0;
    for (int k = 0; k < 4; k++) out |= ((a >> (8 * k) & 255) * (b >> (8 * k) & 255) + 127) / 255 << (8 * k);
    return out;
}

}  // namespace

Painter::V Painter::Map(const Vertex& v, float dx, float dy, uint32_t tint) const {
    uint32_t c = Mul(v.argb, tint);
    return V{ox_ + (v.x + dx) * s_,
             oy_ + (v.y + dy) * s_,
             v.u,
             v.v,
             float(c >> 16 & 255) / 255.0f,
             float(c >> 8 & 255) / 255.0f,
             float(c & 255) / 255.0f,
             float(c >> 24) / 255.0f};
}

void Painter::Triangle(const V& a, const V& b, const V& c, const Image* tex) {
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-6f) return;
    const int y0 = std::max(0, int(std::floor(std::min({a.y, b.y, c.y}))));
    const int y1 = std::min(h_ - 1, int(std::ceil(std::max({a.y, b.y, c.y}))));
    const float minx = std::min({a.x, b.x, c.x}), maxx = std::max({a.x, b.x, c.x});
    if (y0 > y1 || maxx < 0 || minx >= w_) return;
    const float inv = 1.0f / area;
    // the barycentric weights as planes over the screen: w = dx * x + dy * y + c (w2 = 1 - w0 - w1)
    const float w0x = -(c.y - b.y) * inv, w0y = (c.x - b.x) * inv;
    const float w0c = ((b.x) * (c.y) - (b.y) * (c.x)) * inv;
    const float w1x = -(a.y - c.y) * inv, w1y = (a.x - c.x) * inv;
    const float w1c = ((c.x) * (a.y) - (c.y) * (a.x)) * inv;
    // each attribute as a plane too
    struct Plane {
        float dx, dy, c;
        float At(float x, float y) const { return dx * x + dy * y + c; }
    };
    auto plane = [&](float pa, float pb, float pc) {
        // pa * w0 + pb * w1 + pc * (1 - w0 - w1)
        return Plane{(pa - pc) * w0x + (pb - pc) * w1x, (pa - pc) * w0y + (pb - pc) * w1y, (pa - pc) * w0c + (pb - pc) * w1c + pc};
    };
    const Plane pr = plane(a.r, b.r, c.r), pg = plane(a.g, b.g, c.g), pb = plane(a.b, b.b, c.b), pa = plane(a.a, b.a, c.a);
    const bool use_tex = tex && !tex->Empty();
    const Plane pu = plane(a.u, b.u, c.u), pv = plane(a.v, b.v, c.v);
    const bool flat = !use_tex && a.r == b.r && b.r == c.r && a.g == b.g && b.g == c.g && a.b == b.b && b.b == c.b &&
                      a.a == b.a && b.a == c.a;
    const float e = 1e-5f;
    for (int y = y0; y <= y1; y++) {
        const float py = y + 0.5f;
        // the row's span: where all three weights are >= 0
        float xl = 0, xr = float(w_);
        auto clip = [&](float dx, float base) {  // dx * x + base >= -e
            if (std::fabs(dx) < 1e-12f) {
                if (base < -e) xr = -1;
                return;
            }
            float x = (-e - base) / dx;
            if (dx > 0) xl = std::max(xl, x);
            else xr = std::min(xr, x);
        };
        const float b0 = w0y * py + w0c, b1 = w1y * py + w1c;
        clip(w0x, b0);
        clip(w1x, b1);
        clip(-(w0x + w1x), 1 - b0 - b1);
        int xs = std::max(0, int(std::ceil(xl - 0.5f))), xe = std::min(w_ - 1, int(std::floor(xr - 0.5f)));
        if (xs > xe) continue;
        uint32_t* row = px_ + size_t(y) * w_;
        float qx = xs + 0.5f;
        if (flat) {
            const float al = a.a;
            if (al <= 0.002f) continue;
            const float sr = a.r * 255.0f * al, sg = a.g * 255.0f * al, sb = a.b * 255.0f * al, k = 1 - al;
            for (int x = xs; x <= xe; x++) {
                uint32_t& d = row[x];
                d = uint32_t(float(d & 255) * k + sr + 0.5f) | uint32_t(float(d >> 8 & 255) * k + sg + 0.5f) << 8 |
                    uint32_t(float(d >> 16 & 255) * k + sb + 0.5f) << 16 | 0xFF000000u;
            }
            continue;
        }
        float r = pr.At(qx, py), g = pg.At(qx, py), bl = pb.At(qx, py), al = pa.At(qx, py);
        float u = pu.At(qx, py), v = pv.At(qx, py);
        for (int x = xs; x <= xe; x++, r += pr.dx, g += pg.dx, bl += pb.dx, al += pa.dx, u += pu.dx, v += pv.dx) {
            float sr = r, sg = g, sb = bl, sa = al;
            if (use_tex) {
                float t[4];
                Sample(*tex, u, v, t);
                sr *= t[0], sg *= t[1], sb *= t[2], sa *= t[3];
            }
            if (sa <= 0.002f) continue;
            sa = std::min(sa, 1.0f);
            uint32_t& d = row[x];
            float dr = float(d & 255), dg = float(d >> 8 & 255), db = float(d >> 16 & 255);
            dr += (sr * 255.0f - dr) * sa;
            dg += (sg * 255.0f - dg) * sa;
            db += (sb * 255.0f - db) * sa;
            d = uint32_t(std::clamp(dr, 0.0f, 255.0f) + 0.5f) | uint32_t(std::clamp(dg, 0.0f, 255.0f) + 0.5f) << 8 |
                uint32_t(std::clamp(db, 0.0f, 255.0f) + 0.5f) << 16 | 0xFF000000u;
        }
    }
}

void Painter::DrawQuad(const Quad& q, const Image* tex, float dx, float dy, uint32_t tint) {
    V v[4];
    for (int i = 0; i < 4; i++) v[i] = Map(q.v[i], dx, dy, tint);
    const Image* t = q.textured ? tex : nullptr;
    Triangle(v[0], v[1], v[2], t);
    Triangle(v[1], v[3], v[2], t);
}

bool Painter::DrawElement(const Panel& p, const std::string& name, const Image* tex, float dx, float dy, uint32_t tint) {
    const Element* e = p.Find(name);
    if (!e) return false;
    for (const Quad& q : e->quads) DrawQuad(q, tex, dx, dy, tint);
    return true;
}

void Painter::DrawElements(const Panel& p, const std::vector<std::string>& names,
                           const std::function<const Image*(const std::string&)>& texture) {
    struct Item {
        float depth;
        size_t order;
        const Quad* q;
        const Image* tex;
    };
    std::vector<Item> items;
    for (const std::string& n : names) {
        const Element* e = p.Find(n);
        if (!e) continue;
        const Image* tex = texture ? texture(n) : nullptr;
        for (const Quad& q : e->quads) items.push_back({q.depth, items.size(), &q, tex});
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.depth > b.depth; });
    for (const Item& it : items) DrawQuad(*it.q, it.tex);
}

void Painter::Fill(float x0, float y0, float x1, float y1, uint32_t argb) {
    Quad q;
    q.v[0] = {x0, y0, 0, 0, argb};
    q.v[1] = {x0, y1, 0, 1, argb};
    q.v[2] = {x1, y0, 1, 0, argb};
    q.v[3] = {x1, y1, 1, 1, argb};
    DrawQuad(q, nullptr);
}

void Painter::DrawImage(const Image& img, float x0, float y0, float x1, float y1, uint32_t tint, float u0, float v0,
                        float u1, float v1) {
    Quad q;
    q.textured = true;
    q.v[0] = {x0, y0, u0, v0, tint};
    q.v[1] = {x0, y1, u0, v1, tint};
    q.v[2] = {x1, y0, u1, v0, tint};
    q.v[3] = {x1, y1, u1, v1, tint};
    DrawQuad(q, &img);
}

float TextWidth(const Font& f, const std::string& s, float size, float spacing) {
    float w = 0;
    for (unsigned char ch : s) {
        const Glyph* g = f.Get(ch);
        if (g) w += (g->w + spacing) * size;
    }
    return w > 0 ? w - spacing * size : 0;
}

float Painter::Text(const Font& f, float x, float y, const std::string& s, uint32_t argb, float size, float spacing) {
    float pen = x;
    for (unsigned char ch : s) {
        const Glyph* g = f.Get(ch);
        if (!g) continue;
        if (ch != ' ' && g->gw > 0 && g->gh > 0) {
            Quad q;
            q.textured = true;
            float gx0 = pen + g->gx * size, gy0 = y + g->gy * size;
            float gx1 = gx0 + g->gw * size, gy1 = gy0 + g->gh * size;
            float u0 = float(g->x) / f.tex.w, v0 = float(g->y) / f.tex.h;
            float u1 = float(g->x + g->gw) / f.tex.w, v1 = float(g->y + g->gh) / f.tex.h;
            q.v[0] = {gx0, gy0, u0, v0, argb};
            q.v[1] = {gx0, gy1, u0, v1, argb};
            q.v[2] = {gx1, gy0, u1, v0, argb};
            q.v[3] = {gx1, gy1, u1, v1, argb};
            DrawQuad(q, &f.tex);
        }
        pen += (g->w + spacing) * size;
    }
    return pen - x;
}

float Painter::TextOutlined(const Font& f, float x, float y, const std::string& s, uint32_t argb, uint32_t edge,
                            float size, float spacing) {
    const float d = 1.0f / s_ * std::max(1.0f, s_ * 0.67f);  // about a screen pixel at 720p
    static const float kDir[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (auto& k : kDir) Text(f, x + k[0] * d, y + k[1] * d, s, edge, size, spacing);
    return Text(f, x, y, s, argb, size, spacing);
}

std::string Latin1Upper(const std::string& in, const Font* f) {
    std::string out;
    for (size_t i = 0; i < in.size();) {
        uint32_t c = uint8_t(in[i]);
        size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        if (n == 2 && i + 1 < in.size()) c = (c & 0x1F) << 6 | (uint8_t(in[i + 1]) & 0x3F);
        else if (n == 3 && i + 2 < in.size()) c = (c & 0x0F) << 12 | (uint8_t(in[i + 1]) & 0x3F) << 6 | (uint8_t(in[i + 2]) & 0x3F);
        else if (n == 4) c = '?';
        i += n;
        if (c == 0xDF) {
            out += "SS";  // German's sharp s in capitals
            continue;
        }
        if (c >= 'a' && c <= 'z') c -= 32;
        else if (c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 0x20;
        else if (c == 0x2019 || c == 0x2018) c = '\'';
        else if (c == 0x2013 || c == 0x2014) c = '-';
        else if (c == 0x2026) {
            out += "...";
            continue;
        } else if (c > 0xFF) c = '?';
        if (f && c >= 0xC0 && !f->Has(c)) {
            // the letter without its accent
            static const char kBase[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTs";
            c = uint8_t(kBase[c - 0xC0]);
        }
        out += char(c);
    }
    return out;
}

void BlurredCover(const Image& src, int w, int h, float dim, std::vector<uint32_t>& out) {
    out.assign(size_t(w) * h, 0xFF000000u);
    if (src.Empty()) return;
    // a small copy covering the screen's shape, blurred, then enlarged
    const int sw = std::max(4, w / 20), sh = std::max(4, h / 20);
    // keep its shape: the long side cropped
    float tx0 = 0, ty0 = 0, tw = float(src.w), th = float(src.h);
    if (float(src.w) / src.h > float(w) / h) {
        tw = src.h * float(w) / h;
        tx0 = (src.w - tw) / 2;
    } else {
        th = src.w * float(h) / w;
        ty0 = (src.h - th) / 2;
    }
    const float sx = tw / sw, sy = th / sh;
    std::vector<float> small(size_t(sw) * sh * 3, 0.0f);
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) {
            float acc[3] = {};
            int n = 0;
            for (int yy = int(ty0 + y * sy); yy < int(ty0 + (y + 1) * sy) && yy < src.h; yy++)
                for (int xx = int(tx0 + x * sx); xx < int(tx0 + (x + 1) * sx) && xx < src.w; xx++, n++) {
                    uint32_t c = src.px[size_t(yy) * src.w + xx];
                    for (int j = 0; j < 3; j++) acc[j] += float(c >> (8 * j) & 255);
                }
            for (int j = 0; j < 3; j++) small[(size_t(y) * sw + x) * 3 + j] = n ? acc[j] / n : 0;
        }
    for (int pass = 0; pass < 3; pass++) {
        std::vector<float> t = small;
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < sw; x++)
                for (int j = 0; j < 3; j++) {
                    float acc = 0;
                    int n = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            int xx = std::clamp(x + dx, 0, sw - 1), yy = std::clamp(y + dy, 0, sh - 1);
                            acc += t[(size_t(yy) * sw + xx) * 3 + j];
                            n++;
                        }
                    small[(size_t(y) * sw + x) * 3 + j] = acc / n;
                }
    }
    for (int y = 0; y < h; y++) {
        float fy = std::clamp((y + 0.5f) * sh / h - 0.5f, 0.0f, float(sh - 1));
        int y0 = int(fy), y1 = std::min(y0 + 1, sh - 1);
        float ay = fy - y0;
        for (int x = 0; x < w; x++) {
            float fx = std::clamp((x + 0.5f) * sw / w - 0.5f, 0.0f, float(sw - 1));
            int x0 = int(fx), x1 = std::min(x0 + 1, sw - 1);
            float ax = fx - x0;
            uint32_t c = 0xFF000000u;
            for (int j = 0; j < 3; j++) {
                float a = small[(size_t(y0) * sw + x0) * 3 + j], b = small[(size_t(y0) * sw + x1) * 3 + j];
                float cc = small[(size_t(y1) * sw + x0) * 3 + j], d = small[(size_t(y1) * sw + x1) * 3 + j];
                float v = ((a + (b - a) * ax) * (1 - ay) + (cc + (d - cc) * ax) * ay) * dim;
                c |= uint32_t(std::clamp(v, 0.0f, 255.0f)) << (8 * j);
            }
            out[size_t(y) * w + x] = c;
        }
    }
}

void Halve(const uint32_t* src, int w, int h, uint32_t* dst, int dst_stride) {
    for (int y = 0; y < h / 2; y++)
        for (int x = 0; x < w / 2; x++) {
            const uint32_t* a = src + size_t(2 * y) * w + 2 * x;
            const uint32_t* b = a + w;
            uint32_t c = 0;
            for (int k = 0; k < 4; k++) {
                uint32_t s = (a[0] >> (8 * k) & 255) + (a[1] >> (8 * k) & 255) + (b[0] >> (8 * k) & 255) + (b[1] >> (8 * k) & 255);
                c |= ((s + 2) / 4) << (8 * k);
            }
            dst[size_t(y) * dst_stride + x] = c;
        }
}

}  // namespace sw::art
