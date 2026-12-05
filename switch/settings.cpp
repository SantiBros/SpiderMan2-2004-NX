#include "switch/settings.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

#include "core/log.h"

namespace sw {

namespace {

Settings g_now, g_start;
GameMode g_mode = GameMode::Remaster;
constexpr const char* kFile = "settings.ini";

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

struct Lang {
    uint32_t code;
    const char* key;
};
const Lang kLanguages[] = {{0, "auto"}, {1, "en"}, {3, "de"}, {4, "fr"}, {5, "es"}, {6, "it"}};

// "auto", "stock" or MHz ("1785", "307.2")
uint32_t Hz(const std::string& v) {
    if (v.empty() || v == "auto") return kClockAuto;
    if (v == "stock") return 0;
    double mhz = std::atof(v.c_str());
    return mhz > 0 && mhz < 5000 ? uint32_t(mhz * 1e6 + 0.5) : 0;
}
std::string Mhz(uint32_t hz) {
    if (hz == kClockAuto) return "auto";
    if (!hz) return "stock";
    char b[24];
    if (hz % 1000000)
        std::snprintf(b, sizeof b, "%.1f", hz / 1e6);
    else
        std::snprintf(b, sizeof b, "%u", hz / 1000000);
    return b;
}
const char* ScreenKey(Screen v) {
    switch (v) {
        case Screen::Blur: return "4:3-blur";
        case Screen::Web: return "4:3-web";
        case Screen::Suit: return "4:3-suit";
        case Screen::Tv: return "4:3-tv";
        case Screen::Tv2000: return "4:3-tv2000";
        case Screen::Wide: return "16:9";
        case Screen::WideClose: return "16:9-close";
        case Screen::Comic: return "4:3-comic";
        case Screen::Skyline: return "4:3-skyline";
        case Screen::Newspaper: return "4:3-newspaper";
        case Screen::Interface: return "4:3-interface";
        default: return "4:3";
    }
}
struct Named {
    const char* key;
    uint32_t value;
};
constexpr Named kHudStyles[] = {{"original", uint32_t(HudStyle::Original)},   {"2002-game", uint32_t(HudStyle::Game2002)},
                                {"2002-style", uint32_t(HudStyle::Style2002)}, {"2004-psp", uint32_t(HudStyle::Psp2004)},
                                {"2004-psp-style", uint32_t(HudStyle::PspStyle2004)}, {"e3", uint32_t(HudStyle::E3)},
                                {"hd", uint32_t(HudStyle::Hd)}, {"hd-alt", uint32_t(HudStyle::HdAlt)}};
// the Remaster functions' keys, after "remaster_" (RemasterFunction's order)
constexpr const char* kFunctionKeys[kRemasterFunctions] = {"photo_mode",      "hud_button",      "achievements",
                                                           "hud_styles",      "higher_resolution", "wide_and_sides",
                                                           "letterboxing",    "sharp_upscaling", "crt_filter",
                                                           "texture_filtering", "other_voices", "controls_page"};
constexpr Named kMenuLanguages[] = {{"auto", 0}, {"en", 1}, {"de", 3}, {"fr", 4}, {"es", 5}, {"it", 6}, {"pt", 7}};
const char* KeyOf(const Named* list, size_t n, uint32_t v) {
    for (size_t i = 0; i < n; i++)
        if (list[i].value == v) return list[i].key;
    return list[0].key;
}
bool ValueOf(const Named* list, size_t n, const std::string& key, uint32_t& v) {
    for (size_t i = 0; i < n; i++)
        if (key == list[i].key) return v = list[i].value, true;
    return false;
}
const char* RumbleKey(Rumble v) {
    switch (v) {
        case Rumble::Off: return "off";
        case Rumble::Low: return "low";
        case Rumble::High: return "high";
        default: return "medium";
    }
}
bool On(const std::string& v, bool def) {
    if (v == "on" || v == "1" || v == "yes" || v == "true") return true;
    if (v == "off" || v == "0" || v == "no" || v == "false") return false;
    return def;
}

}  // namespace

Settings DefaultSettings() { return Settings{}; }

void SetGameMode(GameMode mode) { g_mode = mode; }
GameMode CurrentMode() { return g_mode; }

Settings WithFunctions(const Settings& s) {
    Settings e = s;
    if (!FunctionOn(s, kFnHudButton)) e.hud = true;
    if (!FunctionOn(s, kFnHudStyles)) e.hud_style = HudStyle::Original;
    if (!FunctionOn(s, kFnHigherResolution)) e.resolution = 480;
    if (!FunctionOn(s, kFnWideAndSides)) e.screen = Screen::Black;
    if (!FunctionOn(s, kFnLetterboxing)) e.letterbox = Letterbox::Off;
    if (!FunctionOn(s, kFnSharpUpscaling)) e.sharp = false;
    if (!FunctionOn(s, kFnCrtFilter)) e.crt = Crt::Off;
    if (!FunctionOn(s, kFnTextureFiltering)) e.anisotropy = 1;
    if (!FunctionOn(s, kFnOtherVoices)) e.voices = 0;
    return e;
}

Settings Effective(const Settings& s) {
    if (g_mode == GameMode::Remaster) return WithFunctions(s);
    Settings e = s;
    e.remaster_off = kAllRemasterFunctions;
    e.resolution = 480;
    e.screen = Screen::Black;
    e.letterbox = Letterbox::Off;
    e.hud_style = HudStyle::Original;
    e.sharp = false;
    e.crt = Crt::Off;
    e.anisotropy = 1;
    e.hud = true;
    e.voices = 0;
    return e;
}

void ClocksFor(const Settings& s, bool docked, uint32_t& cpu, uint32_t& gpu, uint32_t& mem) {
    // a medium overclock, as Pepperland's: the CPU at 1581 MHz, the GPU at 614.4 MHz in handheld mode (its docked
    // clock, 768 MHz, docked), the memory at the console's own clock
    cpu = s.cpu_hz == kClockAuto ? 1581000000u : s.cpu_hz;
    gpu = s.gpu_hz == kClockAuto ? (docked ? 768000000u : 614400000u) : s.gpu_hz;
    mem = s.mem_hz == kClockAuto ? 0u : s.mem_hz;
}
Settings& CurrentSettings() { return g_now; }
const Settings& StartSettings() { return g_start; }
void StartWithCurrentSettings() { g_start = g_now; }

void LoadSettings() {
    std::ifstream f(kFile);
    Settings s;
    std::string line;
    uint32_t version = 0;  // settings=N; before 0.2.1 there was none, and stock clocks were the default; 2 (0.2.1 to
                           // 0.4.1) wrote Auto clocks as the default; 3 (0.5.0's first files) the system's, and
                           // deko3d as the default renderer; 4 OpenGL the default, deko3d only when chosen
    bool auto_clock[3] = {};
    while (f && std::getline(f, line)) {
        size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line.resize(hash);
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
        for (char& c : v) c = char(std::tolower(uint8_t(c)));
        if (k == "language") {
            for (const Lang& l : kLanguages)
                if (v == l.key) s.language = l.code;
        } else if (k == "voices") {
            for (const Lang& l : kLanguages)
                if (v == l.key) s.voices = l.code;
        } else if (k == "resolution") {
            int n = std::atoi(v.c_str());
            if (n == 480 || n == 720 || n == 1080) s.resolution = uint32_t(n);
        } else if (k == "screen") {
            s.screen = v == "16:9" ? Screen::Wide : v == "16:9-close" ? Screen::WideClose : v == "4:3-blur" ? Screen::Blur : v == "4:3-web" ? Screen::Web
                                                                                        : v == "4:3-suit" ? Screen::Suit
                                                                                        : v == "4:3-tv"   ? Screen::Tv
                                                                                        : v == "4:3-tv2000" ? Screen::Tv2000
                                                                                        : v == "4:3-comic" ? Screen::Comic
                                                                                        : v == "4:3-skyline" ? Screen::Skyline
                                                                                        : v == "4:3-newspaper" ? Screen::Newspaper
                                                                                        : v == "4:3-interface" ? Screen::Interface : Screen::Black;
        } else if (k == "letterbox") {
            s.letterbox = v == "wide" || v == "on" ? Letterbox::Wide : v == "close" ? Letterbox::Close : Letterbox::Off;
        } else if (k == "hud_style") {
            uint32_t h;
            if (ValueOf(kHudStyles, std::size(kHudStyles), v, h)) s.hud_style = HudStyle(h);
        } else if (k == "menu_language") {
            uint32_t m;
            if (ValueOf(kMenuLanguages, std::size(kMenuLanguages), v, m)) s.menu_language = m;
        } else if (k == "state_slot") {
            int n = std::atoi(v.c_str());
            if (n >= 1 && n <= int(kStateSlots)) s.state_slot = uint32_t(n);
        } else if (k == "upscaling") {
            s.sharp = v == "sharp";
        } else if (k == "crt") {
            s.crt = v == "light" ? Crt::Light : v == "strong" ? Crt::Strong : Crt::Off;
        } else if (k == "anisotropic") {
            int n = std::atoi(v.c_str());
            if (n == 2 || n == 4 || n == 8 || n == 16) s.anisotropy = uint32_t(n);
            else if (v == "off") s.anisotropy = 1;
        } else if (k == "buttons") {
            s.buttons = v == "switch" ? Buttons::Switch : Buttons::Xbox;
        } else if (k == "rumble") {
            s.rumble = v == "off" ? Rumble::Off : v == "low" ? Rumble::Low : v == "high" ? Rumble::High : Rumble::Medium;
        } else if (k == "settings") {
            version = uint32_t(std::atoi(v.c_str()));
        } else if (k == "cpu_clock") {
            s.cpu_hz = Hz(v);
            auto_clock[0] = s.cpu_hz == kClockAuto;
        } else if (k == "gpu_clock") {
            s.gpu_hz = Hz(v);
            auto_clock[1] = s.gpu_hz == kClockAuto;
        } else if (k == "memory_clock") {
            s.mem_hz = Hz(v);
            auto_clock[2] = s.mem_hz == kClockAuto;
        } else if (k == "counter") {
            s.counter = v == "full" ? Counter::Full : v == "fps" ? Counter::Fps : Counter::Off;
        } else if (k == "volume") {
            int n = std::atoi(v.c_str());
            if (n >= 0 && n <= 100) s.volume = uint32_t(n);
        } else if (k == "renderer") {
            // "gpu" up to 0.4.1: OpenGL
            s.renderer = v == "cpu" ? Renderer::Cpu : v == "deko3d" ? Renderer::Deko3d : Renderer::OpenGl;
        } else if (k == "deko3d_failed") {
            s.deko3d_failed = On(v, false);
        } else if (k == "hud") {
            s.hud = v != "hidden" && v != "off";

        } else if (k == "render_thread") {
            s.render_thread = On(v, true);
        } else if (k == "startup_log") {
            s.startup_log = On(v, false);
        } else if (k == "mode") {
            s.mode = v == "original" ? GameMode::Original : GameMode::Remaster;
        } else if (k.rfind("remaster_", 0) == 0) {
            for (uint32_t f = 0; f < kRemasterFunctions; f++)
                if (k == std::string("remaster_") + kFunctionKeys[f]) SetFunction(s, RemasterFunction(f), On(v, true));
        } else if (k == "game_file") {
            // kept as written (the value was lowered above)
            std::string raw = Trim(line.substr(eq + 1));
            s.game_file = raw;
        }
    }
    if (version < 3 && (auto_clock[0] || auto_clock[1] || auto_clock[2])) {
        // Auto was the default from 0.2.1 to 0.4.1 and written as such: an overclock nobody asked for. The system's
        // clocks now, until the player chooses an overclock
        if (auto_clock[0]) s.cpu_hz = 0;
        if (auto_clock[1]) s.gpu_hz = 0;
        if (auto_clock[2]) s.mem_hz = 0;
        LOGI("settings: the Auto clocks an older version wrote as its default are the system's clocks now");
    }
    if (version < 4 && s.renderer == Renderer::Deko3d) {
        // 0.5.0's first files wrote deko3d as their default, nobody's choice: it closed the port at its first start
        // on a console. OpenGL now, deko3d when chosen again in a menu
        s.renderer = Renderer::OpenGl;
        LOGI("settings: deko3d, the default 0.5.0 first wrote, is OpenGL now (deko3d stays a choice in the menus)");
    }
    g_now = g_start = s;
    g_mode = s.mode;
}

void SaveSettings() {
    const Settings& s = g_now;
    const char* lang = "auto";
    const char* voices = "auto";
    for (const Lang& l : kLanguages) {
        if (s.language == l.code) lang = l.key;
        if (s.voices == l.code) voices = l.key;
    }
    std::ostringstream o;
    o << "# Spider-Man 2 (Xbox) for Switch: the port's settings, changed in its debug menu (hold ZL + ZR, press -).\n"
         "# Delete this file to go back to the recommended settings.\n"
      << "settings=4\n"
      << "language=" << lang << "        # auto (the console's), en, es, fr, de, it\n"
      << "voices=" << voices << "          # auto (the language's, if your copy has them), en, es, fr, de, it\n"
      << "resolution=" << s.resolution << "p" << (s.resolution < 1000 ? "      " : "     ")
      << "# 480p (the console's), 720p, 1080p\n"
      << "screen=" << ScreenKey(s.screen) << "    # 4:3, 4:3-blur, 4:3-web, 4:3-suit, 4:3-tv2000, 4:3-tv (70s), 4:3-comic,\n"
         "                     # 4:3-skyline, 4:3-newspaper, 4:3-interface, 16:9, 16:9-close\n"
      << "letterbox=" << (s.letterbox == Letterbox::Wide ? "wide " : s.letterbox == Letterbox::Close ? "close" : "off  ")
      << "      # with a 4:3 screen, the 16:9 picture letterboxed in it: off, wide, close\n"
      << "hud_style=" << KeyOf(kHudStyles, std::size(kHudStyles), uint32_t(s.hud_style))
      << "   # original, 2002-game, 2002-style, 2004-psp, 2004-psp-style, e3, hd, hd-alt\n"
      << "upscaling=" << (s.sharp ? "sharp" : "smooth") << "  # smooth, sharp\n"
      << "crt=" << (s.crt == Crt::Light ? "light " : s.crt == Crt::Strong ? "strong" : "off   ") << "       # the CRT filter: off, light, strong\n"
      << "anisotropic=" << (s.anisotropy > 1 ? std::to_string(s.anisotropy) + "x" : std::string("off"))
      << "   # texture filtering: off, 2x, 4x, 8x, 16x\n"
      << "rumble=" << RumbleKey(s.rumble) << "      # off, low, medium, high\n"
      << "buttons=" << (s.buttons == Buttons::Switch ? "switch" : "xbox  ") << "      # xbox (by position, as the Xbox's), switch (by letter)\n"
      << "cpu_clock=" << Mhz(s.cpu_hz) << "      # stock (the console's own, no overclock), auto, or MHz\n"
      << "gpu_clock=" << Mhz(s.gpu_hz) << "\n"
      << "memory_clock=" << Mhz(s.mem_hz) << "\n"
      << "counter=" << (s.counter == Counter::Full ? "full" : s.counter == Counter::Fps ? "fps" : "off")
      << "         # the frame-rate counter: off, fps, full\n"
      << "volume=" << s.volume << "          # percent\n"
      << "renderer=" << (s.renderer == Renderer::Cpu ? "cpu   " : s.renderer == Renderer::OpenGl ? "opengl" : "deko3d")
      << "     # opengl, deko3d (experimental), cpu\n"
      << "deko3d_failed=" << (s.deko3d_failed ? "yes" : "no ") << "  # deko3d stopped in its first minute: OpenGL until deko3d is chosen again\n"
      << "hud=" << (s.hud ? "shown " : "hidden") << "          # the game's HUD in play (- and R3 change it)\n"
      << "render_thread=" << (s.render_thread ? "on" : "off") << "\n"
      << "startup_log=" << (s.startup_log ? "on" : "off") << "     # the log on screen while the game starts\n"
      << "mode=" << (s.mode == GameMode::Original ? "original" : "remaster") << "       # the last one chosen at start: original, remaster\n"
      << "game_file=" << s.game_file << "\n"
      << "menu_language=" << KeyOf(kMenuLanguages, std::size(kMenuLanguages), s.menu_language)
      << "    # the port's menus: auto, en, es, fr, de, it, pt\n"
      << "state_slot=" << s.state_slot << "         # the debug menu's save state slot, 1 to " << kStateSlots << "\n"
      << "# Remaster Mode's functions, each on or off (off: as in Original Mode, the others staying)\n";
    for (uint32_t f = 0; f < kRemasterFunctions; f++)
        o << "remaster_" << kFunctionKeys[f] << "=" << (FunctionOn(s, RemasterFunction(f)) ? "on" : "off") << "\n";
    std::string text = o.str();
    std::string tmp = std::string(kFile) + ".new";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) ok = std::fclose(f) == 0 && ok;
    if (ok) {
        std::remove(kFile);
        ok = std::rename(tmp.c_str(), kFile) == 0;
    }
    if (!ok) LOGW("settings: %s could not be written", kFile);
}

}  // namespace sw
