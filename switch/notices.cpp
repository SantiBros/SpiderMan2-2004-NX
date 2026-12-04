#include "switch/notices.h"

#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

#include "core/log.h"
#include "game/achievements.h"
#include "game/features.h"
#include "switch/icons.h"
#include "switch/menu.h"
#include "switch/screen.h"
#include "switch/settings.h"

namespace sw::notices {

namespace {

// colours, red in the low byte (the debug menu's)
constexpr uint32_t kPanel = 0xEC2A170Eu;
constexpr uint32_t kRed = 0xFF2E10C8u;
constexpr uint32_t kAmber = 0xFF40C8FFu;
constexpr uint32_t kWhite = 0xFFFFFFFFu;
constexpr uint32_t kDim = 0xFFD0D0D0u;
constexpr uint32_t kGray = 0xFF9A9A9Au;
constexpr uint32_t kLine = 0x30FFFFFFu;

constexpr int kToastLayer = 2, kPhotoLayer = 3;

uint64_t NowMs() { return armTicksToNs(armGetSystemTick()) / 1000000; }

struct Toast {
    std::string title, line1, line2;  // in the font's code page
    uint32_t accent = kRed;
    uint64_t ms = 4000;
    const char* icon = nullptr;       // an achievement's icon at the left
};
std::deque<Toast> g_queue;
uint64_t g_toast_until = 0;
bool g_toast_shown = false;

bool Es() { return sm2::achievements::Language() == 1; }

void Push(const std::string& title, const std::string& line1, const std::string& line2, uint32_t accent, uint64_t ms,
          const char* icon = nullptr) {
    if (g_queue.size() >= 16) g_queue.pop_front();
    g_queue.push_back({Cp437(title), Cp437(line1), Cp437(line2), accent, ms, icon});
}

void ShowToast(const Toast& t) {
    // an achievement's: its icon three times its size on the left, the text beside it
    const int icon = t.icon ? icons::TileSize(3) : 0;
    const int tx = t.icon ? 18 + icon + 18 : 24;
    int w = std::max({TextWidth(t.title), TextWidth(t.line1), TextWidth(t.line2)}) + tx + 24;
    w = std::clamp(w, 360, 1200);
    const int h = t.line2.empty() && !t.icon ? 64 : 84;
    Canvas c;
    c.Reset(uint32_t(w), uint32_t(h), kPanel);
    c.Rect(0, 0, 6, h, t.accent);
    c.Rect(0, h - 1, w, h, kLine);
    if (t.icon) icons::DrawTile(c, 18, (h - icon) / 2, t.icon, 3, true, t.accent);
    c.Text(tx, 10, t.title, kGray);
    c.Text(tx, 34, t.line1, kWhite);
    if (!t.line2.empty()) c.Text(tx, 56, t.line2, kDim);
    SetOverlay(kToastLayer, c, (1280 - w) / 2, 16);
}

void Toasts(uint64_t now) {
    if (g_toast_shown && now < g_toast_until) return;
    if (g_queue.empty()) {
        if (g_toast_shown) SetOverlay(kToastLayer, Canvas{}, 0, 0);
        g_toast_shown = false;
        return;
    }
    // the debug menu covers the middle of the screen: notices wait for it
    if (menu::IsOpen()) {
        if (g_toast_shown) SetOverlay(kToastLayer, Canvas{}, 0, 0);
        g_toast_shown = false;
        return;
    }
    Toast t = g_queue.front();
    g_queue.pop_front();
    ShowToast(t);
    g_toast_shown = true;
    g_toast_until = now + t.ms;
}

void Achievements() {
    namespace ach = sm2::achievements;
    for (const ach::Notice& n : ach::TakeNew()) {
        char count[64];
        std::snprintf(count, sizeof count, "%u / %u", ach::Unlocked(), ach::Total());
        if (n.info) {
            Push(std::string(Es() ? "LOGRO DESBLOQUEADO  " : "ACHIEVEMENT UNLOCKED  ") + count, ach::Name(*n.info),
                 ach::Desc(*n.info), n.info->game_award ? kRed : kAmber, 4500, n.info->id);
        } else {
            char line[96];
            std::snprintf(line, sizeof line, Es() ? "%u logros desbloqueados" : "%u achievements unlocked", n.bulk);
            Push(std::string(Es() ? "LOGROS  " : "ACHIEVEMENTS  ") + count, line,
                 Es() ? "Los premios que ya tiene tu partida." : "The awards your save already has.", kRed, 4500,
                 "mega_champ");
        }
    }
}

void Events() {
    for (sm2::Event e : sm2::TakeEvents()) {
        switch (e) {
            case sm2::Event::HudHidden:
            case sm2::Event::HudShown: {
                bool hidden = e == sm2::Event::HudHidden;
                CurrentSettings().hud = !hidden;
                SaveSettings();
                Push(Es() ? (hidden ? "HUD OCULTO" : "HUD VISIBLE") : (hidden ? "HUD HIDDEN" : "HUD SHOWN"),
                     Es() ? (hidden ? "- y R3 lo muestran de nuevo." : "- y R3 lo ocultan.")
                          : (hidden ? "- and R3 show it again." : "- and R3 hide it."),
                     "", kAmber, 2500);
                break;
            }
            case sm2::Event::PhotoRefused:
                Push(Es() ? "MODO FOTO" : "PHOTO MODE",
                     Es() ? "Solo mientras juegas: no en men\xC3\xBAs, escenas ni cargas."
                          : "Only while playing: not in menus, cutscenes or loading.",
                     "", kAmber, 3000);
                break;
            case sm2::Event::PhotoTurnedOff:
                Push(Es() ? "MODO FOTO" : "PHOTO MODE",
                     Es() ? "Desactivado en la p\xC3\xA1gina Remaster del men\xC3\xBA antes del juego."
                          : "Turned off on the Remaster page of the menu before the game.",
                     "", kAmber, 3000);
                break;
            case sm2::Event::PhotoOn:
            case sm2::Event::PhotoOff:
                break;
        }
    }
}

// photo mode's bar at the bottom: its name, the filter, the controls; D-pad up takes it away for clean pictures (a
// new filter's name then shows for a moment)
struct PhotoShown {
    bool on = false, help = false;
    int filter = -1;
    uint64_t flash_until = 0;
    bool flashing = false;
} g_photo;

void Photo(uint64_t now) {
    bool on = sm2::PhotoOn();
    if (!on) {
        if (g_photo.on) SetOverlay(kPhotoLayer, Canvas{}, 0, 0);
        g_photo = PhotoShown{};
        return;
    }
    bool help = sm2::PhotoHelp();
    int filter = sm2::PhotoFilter();
    bool flash = false;
    if (g_photo.on && filter != g_photo.filter && !help) g_photo.flash_until = now + 1500;
    flash = !help && now < g_photo.flash_until;
    if (g_photo.on && help == g_photo.help && filter == g_photo.filter && flash == g_photo.flashing) return;
    g_photo.on = true;
    g_photo.help = help;
    g_photo.filter = filter;
    g_photo.flashing = flash;
    const int lang = Es() ? 1 : 0;
    std::string name = Cp437(sm2::PhotoFilterName(filter, lang));
    char which[16];
    std::snprintf(which, sizeof which, " (%d/%d)", filter + 1, sm2::kPhotoFilters);
    if (!help) {
        if (!flash) {
            SetOverlay(kPhotoLayer, Canvas{}, 0, 0);
            return;
        }
        std::string s = name + which;
        int w = TextWidth(s) + 40;
        Canvas c;
        c.Reset(uint32_t(w), 36, kPanel);
        c.Text(20, 10, s, kWhite);
        SetOverlay(kPhotoLayer, c, (1280 - w) / 2, 720 - 36 - 24);
        return;
    }
    const char* title = lang ? "MODO FOTO" : "PHOTO MODE";
    const char* l1 = lang ? "Stick izq.: mover  Stick der.: mirar  ZL/ZR: bajar/subir  L/R: zoom"
                          : "Left stick: move  Right stick: look  ZL/ZR: down/up  L/R: zoom";
    const char* l2 = lang ? "Izq./Der.: filtro  R3: reiniciar  Arriba: ocultar  +: salir"
                          : "Left/Right: filter  R3: reset  Up: hide this  +: exit";
    const char* l3 = lang ? "Bot\xC3\xB3n de captura: guarda la foto en el \xC3\xA1lbum de la consola."
                          : "Capture button: saves the picture in the console's album.";
    const int w = 1200, h = 100;
    Canvas c;
    c.Reset(w, h, kPanel);
    c.Rect(0, 0, w, 4, kRed);
    int x = c.Text(24, 12, title, kAmber);
    std::string f = std::string(lang ? "Filtro: " : "Filter: ") + "< " + name + " >" + which;
    c.Text(x + 32, 12, f, kWhite);
    c.Text(24, 36, Cp437(l1), kDim);
    c.Text(24, 56, Cp437(l2), kDim);
    c.Text(24, 76, Cp437(l3), kGray);
    SetOverlay(kPhotoLayer, c, (1280 - w) / 2, 720 - h - 12);
}

}  // namespace

void Start() { sm2::SetHudHidden(!CurrentSettings().hud); }

void Update() {
    uint64_t now = NowMs();
    Achievements();
    Events();
    Toasts(now);
    Photo(now);
}

}  // namespace sw::notices
