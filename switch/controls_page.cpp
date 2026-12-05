#include "switch/controls_page.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "game/button_icons.h"
#include "game/features.h"
#include "switch/art_draw.h"
#include "switch/menu.h"
#include "switch/port_text.h"
#include "switch/settings.h"

namespace sw::controls_page {

namespace {

using art::Argb;
using text::Tr;

constexpr int kLayer = 4;
constexpr float kScale = 1.5f;  // the game's units: 480 high on the 720 lines, 853 across the 1280

// the game's colours (as the pre-launch menu has them, from its pause menu)
constexpr uint32_t kWhite = Argb(255, 255, 251, 255);
constexpr uint32_t kLight = Argb(255, 207, 203, 207);
constexpr uint32_t kDim = Argb(255, 120, 124, 140);
constexpr uint32_t kYellow = Argb(255, 230, 205, 63);
constexpr uint32_t kEdge = Argb(255, 0, 0, 0);
constexpr uint32_t kPanel = Argb(255, 16, 24, 44);
constexpr uint32_t kFrame = Argb(255, 92, 108, 140);
constexpr uint32_t kRed = Argb(255, 214, 52, 40);

// the button font's glyphs: the Xbox's buttons, drawn as the Switch's (sm2::button_icons)
// (as numbers: the font's codes, 33 to 49)
constexpr char kR = 33, kA = 34, kX = 35, kY = 36, kB = 37, kL = 38, kWhiteBtn = 39, kBlackBtn = 40, kUp = 41, kDown = 44,
               kStart = 45, kLeftRight = 46, kBack = 49;

struct Fonts {
    art::Font neue, serpentine, buttons;  // buttons: the game's own picture, made into the Switch's for each layout
    art::Font shown;
    int shown_for = -1;
};
std::unique_ptr<Fonts> g_fonts;

// a key: a button's icon, or words (a stick, L3, "+" between two)
struct Key {
    char glyph = 0;
    const char* words = nullptr;
};
struct Row {
    std::vector<Key> keys;
    const char* action;
};

Key G(char g) { return Key{g, nullptr}; }
Key W(const char* w) { return Key{0, w}; }

std::vector<Row> GameRows() {
    return {
        {{W("L stick")}, "Move"},
        {{W("R stick")}, "Camera"},
        {{G(kA)}, "Jump (hold: a charged jump)"},
        {{G(kX)}, "Attack, use"},
        {{G(kY)}, "Web: tie up, disarm"},
        {{G(kB)}, "Dodge when your head flashes"},
        {{G(kR)}, "Web swing"},
        {{G(kL)}, "Sprint (hold)"},
        {{G(kL), W("+"), G(kR)}, "Web zip"},
        {{G(kBlackBtn), W("/"), G(kUp)}, "Spider reflexes"},
        {{G(kWhiteBtn)}, "Camera behind Spider-Man"},
        {{G(kDown)}, "Camera lock"},
        {{G(kStart)}, "Pause"},
        {{G(kBack)}, "Map (a quick press)"},
    };
}

std::vector<Row> PortRows() {
    std::vector<Row> rows;
    if (FunctionOn(CurrentSettings(), kFnPhotoMode)) rows.push_back({{G(kBack), W("+"), W("L3")}, "Photo mode"});
    if (FunctionOn(CurrentSettings(), kFnHudButton)) rows.push_back({{G(kBack), W("+"), W("R3")}, "Hide or show the HUD"});
    rows.push_back({{G(kL), G(kR), W("+"), G(kBack)}, "Port menu"});
    rows.push_back({{G(kStart), W("+"), G(kBack)}, "Quit (hold for a second)"});
    rows.push_back({{G(kBack)}, "This page (on the pause screen)"});
    return rows;
}

std::vector<Row> PhotoRows() {
    return {
        {{W("Sticks")}, "Move, look"},
        {{G(kL), W("/"), G(kR)}, "Down, up"},
        {{G(kWhiteBtn), W("/"), G(kBlackBtn)}, "Zoom"},
        {{G(kLeftRight)}, "Filter"},
        {{G(kUp)}, "Hide the bar"},
        {{W("R3")}, "Camera back to the start"},
        {{G(kStart)}, "Back to the game"},
    };
}

const art::Font& Buttons() {
    const int layout = int(CurrentSettings().buttons);
    Fonts& f = *g_fonts;
    if (f.shown_for != layout) {
        f.shown = f.buttons;
        if (f.buttons.tex.w == sm2::button_icons::kWidth && f.buttons.tex.h == sm2::button_icons::kHeight)
            sm2::button_icons::Make(layout, f.buttons.tex.px.data(), f.shown.tex.px.data());
        f.shown_for = layout;
    }
    return f.shown;
}

std::string Up(const char* en, const art::Font& f) { return art::Latin1Upper(Tr(en), &f); }

// sizes: the icons' pictures (26 of the font's 39) about as tall as the text's capitals (12 of its 16)
constexpr float kIcon = 0.72f, kText = 0.9f, kRowH = 22.0f;
// from a line's middle to the top of the font's cell: the icons' pictures from 8 to 34, the capitals from 3 to 15
float IconTop(float y) { return y - 21.0f * kIcon; }
float TextTop(float y, float size) { return y - 9.0f * size; }

// a row's keys from x, their middle at y; returns the x after them
float Keys(art::Painter& p, const Row& r, float x, float y) {
    const Fonts& f = *g_fonts;
    for (const Key& k : r.keys) {
        if (k.glyph) {
            x += p.Text(Buttons(), x, IconTop(y), std::string(1, k.glyph), 0xFFFFFFFFu, kIcon) + 1;
        } else {
            std::string w = k.words[0] == '+' || k.words[0] == '/' ? std::string(k.words) : Up(k.words, f.neue);
            x += p.Text(f.neue, x + 2, TextTop(y, kText * 0.85f), w, kLight, kText * 0.85f) + 5;
        }
    }
    return x;
}

// the action's words from x to right, made smaller when they would not fit
void Action(art::Painter& p, const char* en, float x, float right, float y, uint32_t colour) {
    const Fonts& f = *g_fonts;
    std::string s = Up(en, f.neue);
    float size = kText, w = art::TextWidth(f.neue, s, size);
    if (w > right - x) size *= (right - x) / w;
    p.Text(f.neue, x, TextTop(y, size), s, colour, size);
}

void Column(art::Painter& p, const std::vector<Row>& rows, float x, float keys_w, float right, float& y) {
    for (const Row& r : rows) {
        Keys(p, r, x, y);
        Action(p, r.action, x + keys_w, right, y, kWhite);
        y += kRowH;
    }
}

void Heading(art::Painter& p, const char* en, float x, float y) {
    const Fonts& f = *g_fonts;
    p.TextOutlined(f.serpentine, x, y, Up(en, f.serpentine), kYellow, kEdge, 0.62f);
}

void DrawPage(Canvas& c) {
    c.Reset(1280, 720, 0xB8000000u);
    // the whole screen's width: 853 of the game's units across, 480 down
    art::Painter p(c.px.data(), int(c.w), int(c.h), kScale, 0, 0);
    const Fonts& f = *g_fonts;
    constexpr float kW = 1280.0f / kScale, kMid = kW / 2;
    // the panel: a frame, a red line at its top
    p.Fill(14, 12, kW - 14, 468, kFrame);
    p.Fill(16, 14, kW - 16, 466, kPanel);
    p.Fill(16, 14, kW - 16, 17, kRed);
    std::string title = Up("Controls", f.serpentine);
    p.TextOutlined(f.serpentine, kMid - art::TextWidth(f.serpentine, title, 0.95f) / 2, 22, title, kWhite, kEdge, 0.95f);
    // the game's on the left, the port's and photo mode's on the right
    constexpr float kLeft = 40, kRight = kMid + 20, kKeys = 104;
    float y = 100;
    Heading(p, "The game", kLeft, 62);
    Column(p, GameRows(), kLeft, kKeys, kMid - 20, y);
    p.Fill(kMid, 66, kMid + 1, 406, kFrame);
    y = 100;
    Heading(p, "The port", kRight, 62);
    Column(p, PortRows(), kRight, kKeys, kW - 36, y);
    if (FunctionOn(CurrentSettings(), kFnPhotoMode)) {
        Heading(p, "Photo mode", kRight, y - 4);
        y += 34;
        Column(p, PhotoRows(), kRight, kKeys, kW - 36, y);
    }
    // the bottom: how to close it
    std::string close = Up("Close", f.neue);
    Row keys{{G(kBack), W("/"), G(kB)}, ""};
    const float kw = 2 * art::TextWidth(Buttons(), std::string(1, kBack), kIcon) + art::TextWidth(f.neue, "/", kText * 0.85f) + 9;
    const float total = kw + 8 + art::TextWidth(f.neue, close, kText);
    const float x = Keys(p, keys, kMid - total / 2, 440);
    p.Text(f.neue, x + 8, TextTop(440, kText), close, kDim, kText);
}

void DrawHint(Canvas& c) {
    const Fonts& f = *g_fonts;
    std::string words = Up("Controls", f.neue);
    const float w = art::TextWidth(Buttons(), std::string(1, kBack), kIcon) + 8 + art::TextWidth(f.neue, words, kText) + 20;
    const int pw = int(w * kScale + 0.5f), ph = int(26 * kScale + 0.5f);
    c.Reset(uint32_t(pw), uint32_t(ph), 0);
    art::Painter p(c.px.data(), pw, ph, kScale, 0, 0);
    p.Fill(0, 0, w, 26, kFrame);
    p.Fill(1, 1, w - 1, 25, kPanel);
    Row r{{G(kBack)}, ""};
    float x = Keys(p, r, 10, 13);
    p.Text(f.neue, x + 6, TextTop(13, kText), words, kWhite, kText);
}

// without the game's fonts: the console's
void DrawPlain(Canvas& c, bool page) {
    auto line = [](const Row& r) {
        std::string k;
        for (const Key& key : r.keys) {
            if (key.words) k += key.words[0] == '+' || key.words[0] == '/' ? key.words : Tr(key.words);
            else switch (key.glyph) {
                case kA: k += CurrentSettings().buttons == Buttons::Switch ? "A" : "B"; break;
                case kB: k += CurrentSettings().buttons == Buttons::Switch ? "B" : "A"; break;
                case kX: k += CurrentSettings().buttons == Buttons::Switch ? "X" : "Y"; break;
                case kY: k += CurrentSettings().buttons == Buttons::Switch ? "Y" : "X"; break;
                case kR: k += "ZR"; break;
                case kL: k += "ZL"; break;
                case kWhiteBtn: k += "L"; break;
                case kBlackBtn: k += "R"; break;
                case kStart: k += "+"; break;
                case kBack: k += "-"; break;
                case kUp: k += "\x18"; break;
                case kDown: k += "\x19"; break;
                case kLeftRight: k += "\x1B\x1A"; break;
                default: break;
            }
            k += " ";
        }
        return std::make_pair(Cp437(k), Cp437(Tr(r.action)));
    };
    if (!page) {
        std::string s = "- " + Cp437(Tr("Controls"));
        c.Reset(uint32_t(TextWidth(s) + 24), 36, 0xEC2A170Eu);
        c.Text(12, 10, s, 0xFFFFFFFFu);
        return;
    }
    c.Reset(1280, 720, 0xB8000000u);
    c.Rect(40, 30, 1240, 690, 0xF02A170Eu);
    c.Text(64, 48, Cp437(Tr("Controls")), 0xFF40C8FFu);
    auto column = [&](const std::vector<Row>& rows, int x, int& y) {
        for (const Row& r : rows) {
            auto [k, a] = line(r);
            c.Text(x, y, k, 0xFFD0D0D0u);
            c.Text(x + 150, y, a, 0xFFFFFFFFu);
            y += 26;
        }
    };
    int y = 96;
    c.Text(64, y, Cp437(Tr("The game")), 0xFF40C8FFu);
    y += 30;
    column(GameRows(), 64, y);
    y = 96;
    c.Text(660, y, Cp437(Tr("The port")), 0xFF40C8FFu);
    y += 30;
    column(PortRows(), 660, y);
    if (FunctionOn(CurrentSettings(), kFnPhotoMode)) {
        y += 14;
        c.Text(660, y, Cp437(Tr("Photo mode")), 0xFF40C8FFu);
        y += 30;
        column(PhotoRows(), 660, y);
    }
    c.Text(64, 650, "- / " + std::string(CurrentSettings().buttons == Buttons::Switch ? "B" : "A") + "  " + Cp437(Tr("Close")),
           0xFF9A9A9Au);
}

// what is on the layer: 0 nothing, 1 the hint, 2 the page; and for which language and layout
int g_shown = 0, g_lang = -1, g_layout = -1;

}  // namespace

void Keep(const art::Art& art) {
    if (!art.Ready()) return;
    g_fonts = std::make_unique<Fonts>();
    g_fonts->neue = art.neue;
    g_fonts->serpentine = art.serpentine;
    g_fonts->buttons = art.buttons;
}

void Draw(Canvas& c, bool page) {
    if (!g_fonts) return DrawPlain(c, page);
    if (page) DrawPage(c);
    else DrawHint(c);
}

void Update() {
    int want = 0;
    if (sm2::Remaster() && sm2::ControlsPageOn() && !menu::IsOpen())
        want = sm2::ControlsPageShown() ? 2 : sm2::PauseScreenUp() ? 1 : 0;
    const int lang = int(text::Current()), layout = int(CurrentSettings().buttons);
    if (want == g_shown && (!want || (lang == g_lang && layout == g_layout))) return;
    g_shown = want;
    g_lang = lang;
    g_layout = layout;
    if (!want) {
        SetOverlay(kLayer, Canvas{}, 0, 0);
        return;
    }
    Canvas c;
    Draw(c, want == 2);
    if (want == 2) SetOverlay(kLayer, c, 0, 0);
    else SetOverlay(kLayer, c, 1280 - int(c.w) - 24, 20);
}

}  // namespace sw::controls_page
