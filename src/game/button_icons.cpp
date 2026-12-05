#include "game/button_icons.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

#include "game/hud_style.h"  // DecodeDxt3, EncodeDxt3

#if !defined(HUD_STYLE_STANDALONE)
#include "core/log.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#endif

namespace sm2::button_icons {

namespace {

// ---- the icons: the font's glyph pictures, 26 pixels square (its I_BUTTON_ICONS.fdf) ----

constexpr int kCell = 26;
struct Cell {
    int x, y;
};
constexpr Cell kTriggerR{7, 10}, kA{35, 10}, kX{63, 10}, kY{91, 10}, kB{119, 10}, kTriggerL{147, 10}, kWhite{175, 10},
    kBlack{203, 10}, kStart{114, 37}, kBack{226, 37};

struct Pic {
    uint32_t px[kCell * kCell];
    uint32_t& at(int x, int y) { return px[y * kCell + x]; }
};

Pic Get(const uint32_t* img, Cell c) {
    Pic p;
    for (int y = 0; y < kCell; y++)
        for (int x = 0; x < kCell; x++) p.at(x, y) = img[(c.y + y) * kWidth + c.x + x];
    return p;
}
void Put(uint32_t* img, Cell c, const Pic& p) {
    for (int y = 0; y < kCell; y++)
        for (int x = 0; x < kCell; x++) img[(c.y + y) * kWidth + c.x + x] = p.px[y * kCell + x];
}

int Lum(uint32_t c) { return int((c & 255) * 77 + (c >> 8 & 255) * 151 + (c >> 16 & 255) * 28) >> 8; }

// letters 6 wide and 10 high, strokes 2 pixels wide, as the game's R and L on its trigger icons
constexpr const char* kZ[10] = {"######", "######", "....##", "...##.", "...##.", "..##..", ".##...", "##....", "######", "######"};
constexpr const char* kR[10] = {"#####.", "######", "##..##", "##..##", "######", "#####.", "##.##.", "##..##", "##..##", "##..##"};
constexpr const char* kL[10] = {"##....", "##....", "##....", "##....", "##....", "##....", "##....", "##....", "######", "######"};

void Letter(Pic& p, const char* const (&rows)[10], int x0, int y0, uint32_t ink) {
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 6; x++)
            if (rows[y][x] == '#') p.at(x0 + x, y0 + y) = ink;
}

// a trigger's pill with two letters for its one: its letter's place (x0..x1, y0..y1) filled with the pill's colour
// of the same row (from column `fill`), then the letters from column `at`
Pic Pill(const Pic& from, int x0, int x1, int y0, int y1, int fill, const char* const (&a)[10],
         const char* const (&b)[10], int at) {
    Pic p = from;
    uint32_t ink = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (Lum(p.at(x, y)) > Lum(ink)) ink = p.at(x, y);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) p.at(x, y) = from.px[y * kCell + fill];
    Letter(p, a, at, 7, ink);
    Letter(p, b, at + 7, 7, ink);
    return p;
}

// Start's and Back's round button with + or - for its triangle: the middle filled with the button's own grey, the
// sign drawn as the triangle was, light with a dark edge on its top and left
Pic Sign(const Pic& from, bool plus) {
    Pic p = from;
    constexpr float cx = 12.5f, cy = 11.5f;
    // the button's grey: the face around the triangle, without the rim's light
    uint32_t r = 0, g = 0, b = 0, n = 0;
    for (int y = 0; y < kCell; y++)
        for (int x = 0; x < kCell; x++) {
            float d = (x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy);
            uint32_t c = p.at(x, y);
            if (d < 7.5f * 7.5f || d > 9.5f * 9.5f || (c >> 24) < 250 || Lum(c) < 60 || Lum(c) > 95) continue;
            r += c & 255, g += c >> 8 & 255, b += c >> 16 & 255, n++;
        }
    const uint32_t face = n ? 0xFF000000u | (b / n) << 16 | (g / n) << 8 | (r / n) : 0xFF4E4E4Eu;
    for (int y = 0; y < kCell; y++)
        for (int x = 0; x < kCell; x++) {
            float d = (x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy);
            if (d <= 7.5f * 7.5f) p.at(x, y) = face;
        }
    constexpr uint32_t kLight = 0xFFC4C4C4u, kDark = 0xFF282828u;
    const int mx = 12, my = 11;
    auto bar = [&](int x0, int y0, int x1, int y1, uint32_t c) {
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) p.at(x, y) = c;
    };
    // the dark edge first, a pixel up and left
    bar(mx - 5, my - 2, mx + 3, my, kDark);
    if (plus) bar(mx - 2, my - 5, mx, my + 3, kDark);
    bar(mx - 4, my - 1, mx + 4, my + 1, kLight);
    if (plus) bar(mx - 1, my - 4, mx + 1, my + 4, kLight);
    return p;
}

}  // namespace

void Make(int layout, const uint32_t* original, uint32_t* out) {
    std::memcpy(out, original, sizeof(uint32_t) * kWidth * kHeight);
    const bool letters = layout == kByLetter;
    // the game's A, B, X and Y: the Switch's button there, by position (the bottom one is B) or by letter
    Put(out, kA, Get(original, letters ? kA : kB));
    Put(out, kB, Get(original, letters ? kB : kA));
    Put(out, kX, Get(original, letters ? kX : kY));
    Put(out, kY, Get(original, letters ? kY : kX));
    // the white and black buttons are the Switch's L and R: the triggers' pills with their letters
    Put(out, kWhite, Get(original, kTriggerL));
    Put(out, kBlack, Get(original, kTriggerR));
    // the triggers are ZL and ZR
    Put(out, kTriggerR, Pill(Get(original, kTriggerR), 5, 13, 6, 16, 15, kZ, kR, 4));
    Put(out, kTriggerL, Pill(Get(original, kTriggerL), 11, 19, 6, 16, 9, kZ, kL, 6));
    // Start and Back are + and -
    Put(out, kStart, Sign(Get(original, kStart), true));
    Put(out, kBack, Sign(Get(original, kBack), false));
}

namespace {
uint64_t Fnv(const uint8_t* p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}
constexpr uint64_t kHash = 0x7bd32699cc6915aaull;  // the game's I_BUTTON_ICONS, its 16384 bytes of blocks
// 8 bytes found only there: the colours of a block of the A icon, at this offset (8 past a 16 byte block)
constexpr uint32_t kSigOffset = 3240;
constexpr uint64_t kSig = 0x5e78e08b2b43a6e9ull;
}  // namespace

bool IsGameTexture(const uint8_t* dxt3, uint32_t size) { return size == kTextureBytes && Fnv(dxt3, size) == kHash; }

namespace {
std::atomic<int> g_layout{kByPosition};
}  // namespace

void SetLayout(int layout) { g_layout.store(layout == kByLetter ? kByLetter : kByPosition, std::memory_order_relaxed); }
int CurrentLayout() { return g_layout.load(std::memory_order_relaxed); }

#if !defined(HUD_STYLE_STANDALONE)
namespace {

int g_applied = -1;               // the layout written in (-1: the game's own)
uint32_t g_va = 0;                // where the texture is (0: not found)
uint32_t g_scan = 0x80000000u;    // the next address the search looks at
uint32_t g_frames = 0;
std::vector<uint8_t> g_original;  // the game's own blocks
std::vector<uint8_t> g_made;      // the icons for g_made_for
int g_made_for = -1;
size_t g_mark = 0;                // a block the icons change: what the check compares

// contiguous memory, where the game's textures are
constexpr uint32_t kFrom = 0x80000000u, kTo = 0x84000000u;
constexpr uint32_t kSlice = 2u << 20;  // searched a frame (64 MB in 32 frames, about a second)

bool Committed(uint32_t va, uint32_t len) {
    for (uint32_t p = va & ~4095u; p < va + len; p += 4096)
        if (!mem::IsCommitted(p)) return false;
    return true;
}
uint8_t* At(uint32_t va) { return static_cast<uint8_t*>(kernel::HostPtr(va)); }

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

// the icons' blocks: the blocks the change leaves as they were keep the game's own bytes
const std::vector<uint8_t>& Made(int layout) {
    if (g_made_for != layout) {
        std::vector<uint32_t> rgba(size_t(kWidth) * kHeight), out(rgba.size());
        hud_style::DecodeDxt3(g_original.data(), kWidth, kHeight, rgba.data());
        Make(layout, rgba.data(), out.data());
        g_made.assign(kTextureBytes, 0);
        hud_style::EncodeDxt3(out.data(), kWidth, kHeight, g_made.data());
        for (int by = 0; by < kHeight / 4; by++)
            for (int bx = 0; bx < kWidth / 4; bx++) {
                bool same = true;
                for (int y = 0; y < 4 && same; y++)
                    for (int x = 0; x < 4 && same; x++) {
                        size_t i = size_t(by * 4 + y) * kWidth + bx * 4 + x;
                        same = rgba[i] == out[i];
                    }
                const size_t at = size_t(by * (kWidth / 4) + bx) * 16;
                if (same) std::memcpy(&g_made[at], &g_original[at], 16);
                else if (!g_mark) g_mark = at;
            }
        g_made_for = layout;
    }
    return g_made;
}

void Write(const std::vector<uint8_t>& blocks) {
    std::memcpy(At(g_va), blocks.data(), kTextureBytes);
    gpu::MarkDataDirty(g_va);
}

}  // namespace

bool Found() { return g_va != 0; }

void Tick() {
    // the game reads its pad on more than one thread: one at a time here
    static std::mutex lock;
    std::unique_lock<std::mutex> hold(lock, std::try_to_lock);
    if (!hold.owns_lock()) return;
    g_frames++;
    const int want = CurrentLayout();
    if (!g_va) {
        if (!Search()) return;
        g_original.assign(At(g_va), At(g_va) + kTextureBytes);
        g_applied = -1;
        LOGI("button icons: the texture at %08X", g_va);
    }
    // still there? a few blocks compared every half second: the game's own back (loaded again) gets the icons again;
    // something else means it went away
    if (g_frames % 15 == 0 && g_applied >= 0) {
        const uint8_t* p = At(g_va);
        bool same = Committed(g_va, kTextureBytes) && std::memcmp(p + g_mark, g_made.data() + g_mark, 16) == 0 &&
                    std::memcmp(p + kSigOffset - 8, g_made.data() + kSigOffset - 8, 16) == 0;
        if (!same) {
            if (Committed(g_va, kTextureBytes) && IsGameTexture(p, kTextureBytes)) {
                g_applied = -1;
            } else {
                LOGI("button icons: the texture left %08X, looked for again", g_va);
                g_va = 0;
                g_applied = -1;
                return;
            }
        }
    }
    if (want != g_applied) {
        Write(Made(want));
        g_applied = want;
        LOGI("button icons: the Switch's buttons, %s", want == kByLetter ? "by letter" : "by position");
    }
}
#else
bool Found() { return false; }
void Tick() {}
#endif

}  // namespace sm2::button_icons
