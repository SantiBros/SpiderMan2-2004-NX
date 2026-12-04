#include "switch/game_art.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace sw::art {

namespace {

uint32_t U32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
float F32(const uint8_t* p) {
    uint32_t u = U32(p);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// the extension table's types
constexpr uint8_t kDds = 4, kFdf = 13, kPanel = 14;

struct Entry {
    std::string name;
    uint8_t type = 0;
    uint32_t offset = 0, size = 0;
};

// a region of the pack: where it starts, its data's start and its directory
struct Region {
    uint64_t start = 0;
    uint32_t size = 0, data = 0;
    std::vector<Entry> entries;
    const Entry* Find(const char* name, uint8_t type) const {
        for (const Entry& e : entries)
            if (e.type == type && e.name == name) return &e;
        return nullptr;
    }
};

class Pack {
public:
    Pack(const ReadFn& read, uint64_t size) : read_(read), size_(size) {}

    bool Open(std::string& why) {
        constexpr uint32_t kTableEnd = 0x8800;
        if (size_ < kTableEnd) return why = "the pack is too small", false;
        table_.resize(kTableEnd);
        if (!read_(0, table_.data(), kTableEnd)) return why = "the pack can't be read", false;
        if (U32(table_.data()) != 0x0B) return why = "not the game's pack (version)", false;
        return true;
    }

    bool FindRegion(const char* name, Region& out, std::string& why) {
        for (uint32_t at = 0x30; at + 56 <= table_.size(); at += 56) {
            const uint8_t* r = table_.data() + at;
            if (std::strncmp(reinterpret_cast<const char*>(r), name, 32) != 0) continue;
            out.start = 0x8800ull + U32(r + 32);
            out.size = U32(r + 36);
            if (out.start + out.size > size_ || out.size < 0x100) return why = std::string(name) + ": outside the pack", false;
            return ReadDirectory(name, out, why);
        }
        why = std::string(name) + ": not in the pack";
        return false;
    }

    bool ReadFile(const Region& reg, const Entry& e, std::vector<uint8_t>& out) {
        uint64_t at = reg.start + reg.data + e.offset;
        if (uint64_t(reg.data) + e.offset + e.size > reg.size) return false;
        out.resize(e.size);
        return read_(at, out.data(), e.size);
    }

private:
    bool ReadDirectory(const char* name, Region& reg, std::string& why) {
        uint8_t head[0x20];
        if (!read_(reg.start, head, sizeof head)) return why = std::string(name) + ": unreadable", false;
        reg.data = U32(head + 0x18);
        if (U32(head) != 0x0B || reg.data < 0x30 || reg.data > 0x40000 || reg.data >= reg.size)
            return why = std::string(name) + ": no directory", false;
        std::vector<uint8_t> dir(reg.data);
        if (!read_(reg.start, dir.data(), reg.data)) return why = std::string(name) + ": unreadable", false;
        auto record = [&](uint32_t at, Entry* e) {
            if (at + 40 > dir.size()) return false;
            const uint8_t* p = dir.data() + at;
            size_t n = 0;
            while (n < 28 && p[n]) {
                if (p[n] <= 0x20 || p[n] >= 0x7F) return false;
                n++;
            }
            if (!n) return false;
            for (size_t i = n; i < 28; i++)
                if (p[i]) return false;
            uint32_t type = U32(p + 28), off = U32(p + 32), size = U32(p + 36);
            if ((type & 0xFFFFFF) || !size || uint64_t(reg.data) + off + size > reg.size) return false;
            if (e) *e = Entry{std::string(reinterpret_cast<const char*>(p), n), uint8_t(type >> 24), off, size};
            return true;
        };
        // the records follow a table of counts: the first three records in a row
        uint32_t start = 0;
        for (uint32_t at = 0x30; at + 120 <= dir.size(); at += 4)
            if (record(at, nullptr) && record(at + 40, nullptr) && record(at + 80, nullptr)) {
                start = at;
                break;
            }
        if (!start) return why = std::string(name) + ": no directory records", false;
        Entry e;
        for (uint32_t at = start; record(at, &e); at += 40) reg.entries.push_back(e);
        return true;
    }

    ReadFn read_;
    uint64_t size_;
    std::vector<uint8_t> table_;
};

// a DXT colour block's four colours (red in the low byte)
void Palette(const uint8_t* b, bool dxt1, uint32_t (&pal)[4]) {
    uint32_t c0 = b[0] | b[1] << 8, c1 = b[2] | b[3] << 8;
    auto rgb = [](uint32_t c, int& r, int& g, int& bl) {
        r = int(c >> 11 & 31), g = int(c >> 5 & 63), bl = int(c & 31);
        r = r << 3 | r >> 2, g = g << 2 | g >> 4, bl = bl << 3 | bl >> 2;
    };
    int r0, g0, b0, r1, g1, b1;
    rgb(c0, r0, g0, b0);
    rgb(c1, r1, g1, b1);
    auto pack = [](int r, int g, int bl, uint32_t a) { return uint32_t(r) | uint32_t(g) << 8 | uint32_t(bl) << 16 | a << 24; };
    pal[0] = pack(r0, g0, b0, 255);
    pal[1] = pack(r1, g1, b1, 255);
    if (!dxt1 || c0 > c1) {
        pal[2] = pack((2 * r0 + r1) / 3, (2 * g0 + g1) / 3, (2 * b0 + b1) / 3, 255);
        pal[3] = pack((r0 + 2 * r1) / 3, (g0 + 2 * g1) / 3, (b0 + 2 * b1) / 3, 255);
    } else {
        pal[2] = pack((r0 + r1) / 2, (g0 + g1) / 2, (b0 + b1) / 2, 255);
        pal[3] = 0;
    }
}

}  // namespace

bool Font::Has(uint32_t code) const {
    const Glyph* g = Get(code);
    return g && (g->gw > 3 || code == ' ');
}

const Glyph* Font::Get(uint32_t code) const {
    if (code < uint32_t(first) || code - first >= glyphs.size()) return nullptr;
    return &glyphs[code - first];
}

const Element* Panel::Find(const std::string& name) const {
    for (const Element& e : elements)
        if (e.name == name) return &e;
    return nullptr;
}

bool Art::Ready() const {
    return !neue.Empty() && !serpentine.Empty() && !buttons.Empty() && !bkg_blue.Empty() && !frontend.Empty() &&
           !pause.Empty();
}

bool DecodeDds(const uint8_t* d, size_t size, Image& out) {
    if (size < 128 || std::memcmp(d, "DDS ", 4) != 0 || U32(d + 4) != 124) return false;
    int h = int(U32(d + 12)), w = int(U32(d + 16));
    uint32_t pf_flags = U32(d + 80);
    char fourcc[5] = {};
    std::memcpy(fourcc, d + 84, 4);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || !(pf_flags & 4)) return false;
    int kind = std::strcmp(fourcc, "DXT1") == 0 ? 1 : std::strcmp(fourcc, "DXT3") == 0 ? 3 : std::strcmp(fourcc, "DXT5") == 0 ? 5 : 0;
    if (!kind) return false;
    const int bw = std::max(1, (w + 3) / 4), bh = std::max(1, (h + 3) / 4), bs = kind == 1 ? 8 : 16;
    if (128 + size_t(bw) * bh * bs > size) return false;
    out.w = w;
    out.h = h;
    out.px.assign(size_t(w) * h, 0);
    const uint8_t* p = d + 128;
    for (int by = 0; by < bh; by++)
        for (int bx = 0; bx < bw; bx++, p += bs) {
            const uint8_t* col = p + (kind == 1 ? 0 : 8);
            uint32_t pal[4];
            Palette(col, kind == 1, pal);
            uint32_t idx = U32(col + 4);
            uint8_t alpha[16];
            if (kind == 3) {
                for (int k = 0; k < 16; k++) alpha[k] = uint8_t((p[k / 2] >> (4 * (k & 1)) & 15) * 17);
            } else if (kind == 5) {
                int a0 = p[0], a1 = p[1];
                uint64_t bits = 0;
                for (int k = 0; k < 6; k++) bits |= uint64_t(p[2 + k]) << (8 * k);
                int ap[8] = {a0, a1};
                for (int j = 2; j < 8; j++)
                    ap[j] = a0 > a1 ? ((8 - j) * a0 + (j - 1) * a1) / 7 : j < 6 ? ((6 - j) * a0 + (j - 1) * a1) / 5 : j == 6 ? 0 : 255;
                for (int k = 0; k < 16; k++) alpha[k] = uint8_t(ap[bits >> (3 * k) & 7]);
            }
            for (int k = 0; k < 16; k++) {
                int x = bx * 4 + (k & 3), y = by * 4 + (k >> 2);
                if (x >= w || y >= h) continue;
                uint32_t c = pal[idx >> (2 * k) & 3];
                if (kind != 1) c = (c & 0x00FFFFFFu) | uint32_t(alpha[k]) << 24;
                out.px[size_t(y) * w + x] = c;
            }
        }
    return true;
}

bool ParseFdf(const std::string& text, Font& out) {
    std::istringstream in(text);
    std::string line;
    int count = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t first = line.find_first_not_of(' ');
        if (first == std::string::npos || line[first] == ';') continue;
        if (std::sscanf(line.c_str(), "cellheight %d ascent %d", &out.cell, &out.ascent) == 2) continue;
        if (std::sscanf(line.c_str(), "firstglyph %d numglyphs %d", &out.first, &count) == 2) {
            if (count <= 0 || count > 1024) return false;
            out.glyphs.assign(size_t(count), Glyph{});
            continue;
        }
        int c;
        Glyph g;
        if (std::sscanf(line.c_str(), " %d x %d y %d w %d gx %d gy %d gw %d gh %d", &c, &g.x, &g.y, &g.w, &g.gx, &g.gy,
                        &g.gw, &g.gh) == 8 &&
            c >= out.first && size_t(c - out.first) < out.glyphs.size())
            out.glyphs[size_t(c - out.first)] = g;
    }
    return out.cell > 0 && !out.glyphs.empty();
}

bool ParsePanel(const uint8_t* b, size_t size, Panel& out) {
    // each element: the class's mark, its matrix and place, the number of its quads; then each quad: 4 points in the
    // element's space, a colour, the 4 screen vertices (x, y, u, v, colour), depth and flags; then its name
    static const uint8_t kMark[16] = {0xAD, 0x5B, 0xCE, 0x7A, 0xA1, 0xA1, 0xA1, 0xA1,
                                      0xA1, 0xA1, 0xA1, 0xA1, 0xA1, 0xA1, 0xA1, 0xA1};
    for (size_t i = 0; i + 0x90 <= size; i += 4) {
        if (std::memcmp(b + i, kMark, 16) != 0) continue;
        uint32_t count = U32(b + i + 0x70);
        if (count >> 24 != 1) continue;
        uint32_t n = count & 0xFFFFFF;
        if (!n || n > 64) continue;
        Element e;
        size_t g = i + 0x90;
        bool ok = true;
        for (uint32_t k = 0; k < n && ok; k++, g += 0xA8) {
            if (g + 0xA8 > size || U32(b + g + 152) != 2) {
                ok = false;
                break;
            }
            Quad q;
            for (int v = 0; v < 4; v++) {
                const uint8_t* p = b + g + 64 + 20 * v;
                q.v[v] = Vertex{F32(p), F32(p + 4), F32(p + 8), F32(p + 12), U32(p + 16)};
            }
            q.depth = F32(b + g + 144);
            q.textured = (U32(b + g + 148) & 2) != 0;
            e.quads.push_back(q);
        }
        if (!ok || g + 8 > size) continue;
        uint32_t len = U32(b + g + 4);
        if (!len || len > 64 || g + 8 + len > size) continue;
        e.name.assign(reinterpret_cast<const char*>(b + g + 8), len - 1);
        out.elements.push_back(std::move(e));
        i = g;  // past it (the loop adds 4)
    }
    return !out.elements.empty();
}

bool Load(const ReadFn& read, uint64_t size, Art& out, std::string& why) {
    Pack pack(read, size);
    if (!pack.Open(why)) return false;
    Region game, logo;
    if (!pack.FindRegion("GAME", game, why) || !pack.FindRegion("SPIDERMANLOGO", logo, why)) return false;
    std::vector<uint8_t> buf;
    auto file = [&](const Region& r, const char* name, uint8_t type) -> bool {
        const Entry* e = r.Find(name, type);
        if (!e || !pack.ReadFile(r, *e, buf)) {
            why = std::string(name) + " missing";
            return false;
        }
        return true;
    };
    auto image = [&](const Region& r, const char* name, Image& img) {
        if (!file(r, name, kDds)) return false;
        if (!DecodeDds(buf.data(), buf.size(), img)) return why = std::string(name) + ": not a DXT picture", false;
        return true;
    };
    auto font = [&](const char* name, Font& f) {
        if (!file(game, name, kFdf)) return false;
        if (!ParseFdf(std::string(buf.begin(), buf.end()), f)) return why = std::string(name) + ": not a font", false;
        return image(game, name, f.tex);
    };
    auto panel = [&](const Region& r, const char* name, Panel& p) {
        if (!file(r, name, kPanel)) return false;
        if (!ParsePanel(buf.data(), buf.size(), p)) return why = std::string(name) + ": no elements", false;
        return true;
    };
    if (!font("I_NEUE", out.neue) || !font("I_SERPENTINE", out.serpentine) || !font("I_BUTTON_ICONS", out.buttons) ||
        !image(logo, "I_LOA_BKG_BLU", out.bkg_blue) || !image(logo, "I_SO_ICON_NORMAL", out.so_normal) ||
        !image(game, "I_BAR_FADE", out.bar_fade) || !panel(logo, "LOADING_SCREEN", out.frontend) ||
        !panel(game, "PM_ALL", out.pause))
        return false;
    // the store's icons are in the regions of the rooms that have the store: the first that has this one
    static const char* kStore[] = {"H74I04", "H71I05", "E42I05", "B07I05", "C24I05", "D27I05", "F57I05", "C18I05",
                                   "D28I05", "E38I05", "F49I05"};
    for (const char* name : kStore) {
        Region r;
        std::string ignored;
        if (pack.FindRegion(name, r, ignored) && r.Find("I_US_STRENGTHUPGRADE", kDds) &&
            image(r, "I_US_STRENGTHUPGRADE", out.upgrade))
            break;
    }
    // the HUD's texture, for the HUD styles' previews: without it they are left out
    if (game.Find("I_IGO_GAUGE", kDds)) image(game, "I_IGO_GAUGE", out.hud);
    why.clear();
    return out.Ready();
}

}  // namespace sw::art
