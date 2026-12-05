#include "switch/menu.h"

#include <switch.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <functional>
#include <string>
#include <vector>

#include "core/log.h"
#include "game/achievements.h"
#include "game/features.h"
#include "game/button_icons.h"
#include "game/hud_style.h"
#include "game/language.h"
#include "game/states.h"
#include "switch/clocks.h"
#include "switch/icons.h"
#include "switch/port_text.h"
#include "switch/rumble.h"
#include "switch/screen.h"
#include "switch/settings.h"
#include "switch/state.h"
#include "switch/update.h"

namespace sw::menu {

namespace {

// colours, red in the low byte
constexpr uint32_t kPanel = 0xEC2A170Eu;   // the start screen's dark blue
constexpr uint32_t kRed = 0xFF2E10C8u;     // the game's red
constexpr uint32_t kRedBand = 0x702E10C8u;
constexpr uint32_t kAmber = 0xFF40C8FFu;
constexpr uint32_t kWhite = 0xFFFFFFFFu;
constexpr uint32_t kDim = 0xFFD0D0D0u;
constexpr uint32_t kGray = 0xFF9A9A9Au;
constexpr uint32_t kOrange = 0xFF3399FFu;
constexpr uint32_t kLine = 0x30FFFFFFu;

uint64_t NowMs() { return armTicksToNs(armGetSystemTick()) / 1000000; }

struct Choice {
    uint32_t value;
    std::string text;
    std::string note;  // in orange while it is chosen: what it costs
};
enum class Kind { Setting, SaveState, LoadState, Achievements, Update, Restore, Close };
// the menu's words are kept in English and shown in the menu language (switch/port_text): every one through Show()
struct Item {
    Kind kind = Kind::Setting;
    std::string label;
    bool gap = false;         // a line above it: a group of its own
    std::function<uint32_t(const Settings&)> get;
    std::function<void(Settings&, uint32_t)> set;
    std::vector<Choice> choices;
    bool next_start = false;  // takes effect when the game starts again
    bool remaster = false;    // Remaster Mode's: Original Mode keeps the Xbox's own (shown, not changed)
    int func = -1;            // its Remaster function (RemasterFunction): turned off on the menu before the game's
                              // Remaster page, it is as in Original Mode (shown, not changed)
    bool mode = false;        // the mode this start plays in: chosen in the pre-launch menu
    bool clock = false;       // the Switch's clocks: only where they can be set
    int module = -1;          // a clock's: 0 CPU, 1 GPU, 2 memory (what its Auto is now)
    std::string help;
};

std::atomic<bool> g_open{false};
std::atomic<bool> g_block{false};      // the buttons that closed the menu are still held
std::atomic<bool> g_combo{false};      // ZL and ZR held: - belongs to the menu
uint32_t g_console_language = 1;
int g_sel = 0;
std::vector<Item> g_items;
std::string g_flash;
uint64_t g_flash_until = 0;
bool g_dirty = true;                   // the menu needs drawing again
uint64_t g_next_live = 0;              // the live numbers' next update
bool g_list = false;                   // the achievements' list in place of the settings
int g_list_top = 0;                    // its first row shown

// the live numbers, every half a second
struct Live {
    uint64_t at = 0, frames = 0, draws = 0;
    double fps = 0, ms = 0, draws_per_frame = 0;
    uint32_t cpu = 0, gpu = 0, mem = 0;
    bool clocks = false;
    uint64_t used_mb = 0, total_mb = 0;
} g_live;

struct Repeat {
    bool held = false;
    uint64_t next = 0;
    bool Fire(bool down, uint64_t now) {
        if (!down) return held = false;
        if (!held) {
            held = true;
            next = now + 350;
            return true;
        }
        if (now >= next) {
            next = now + 110;
            return true;
        }
        return false;
    }
} g_rep[4];

// where the menu is on screen, for the touch screen
constexpr int kPanelW = 960;
int g_panel_x = 160, g_panel_y = 0, g_panel_h = 0;
struct Row {
    int y0 = 0, y1 = 0;
};
std::vector<Row> g_rows;
int g_value_x0 = 0, g_value_mid = 0;
bool g_touching = false;
int g_touch_x = 0, g_touch_y = 0;

// in its own words, UTF-8 (7: Portuguese, the menus' only)
const char* LanguageName(uint32_t code) { return text::NativeName(text::FromCode(code)); }

// what the menu shows: the English translated into the menu language, in the font's code page
std::string Show(const std::string& en) { return Cp437(text::Message(en)); }

// in the menu's sentences
const char* EnglishName(uint32_t code) {
    switch (code) {
        case 3: return "German";
        case 4: return "French";
        case 5: return "Spanish";
        case 6: return "Italian";
        default: return "English";
    }
}

std::string MhzText(uint32_t hz) {
    char b[24];
    if (hz % 1000000)
        std::snprintf(b, sizeof b, "%.1f MHz", hz / 1e6);
    else
        std::snprintf(b, sizeof b, "%u MHz", hz / 1000000);
    return b;
}

void Build() {
    const bool docked = clocks::Docked();
    g_items.clear();

    // the languages the game has, and the voices the player's copy of it has (known once the game opened its disc)
    const uint32_t kCodes[] = {1, 5, 4, 3, 6};
    const uint32_t on_copy = sm2::VoicesOnCopy();
    const uint32_t text = CurrentSettings().language ? CurrentSettings().language : g_console_language;
    auto on = [&](uint32_t code) { return !on_copy || (on_copy >> code & 1); };
    std::string copy_has;
    for (uint32_t code : kCodes)
        if (on_copy >> code & 1) copy_has += std::string(copy_has.empty() ? "" : ", ") + EnglishName(code);

    Item mode;
    mode.label = "Mode";
    mode.mode = true;
    mode.get = [](const Settings&) { return uint32_t(CurrentMode()); };
    mode.set = [](Settings&, uint32_t) {};
    mode.choices = {{uint32_t(GameMode::Original), "Original", ""}, {uint32_t(GameMode::Remaster), "Remaster", ""}};
    mode.help = "Chosen at every start, in the pre-launch menu. Original: the game as it was released on the Xbox, "
                "none of the port's additions. Remaster: photo mode, the HUD button, achievements, the picture settings.";
    g_items.push_back(mode);

    // the port's menus' own language, at once
    Item ml;
    ml.label = "Menu language";
    ml.get = [](const Settings& s) { return s.menu_language; };
    ml.set = [](Settings& s, uint32_t v) { s.menu_language = v; };
    ml.choices = {{0, std::string("Auto (") + LanguageName(text::CodeOf(text::Auto())) + ")", ""}};
    for (uint32_t code : {1u, 5u, 4u, 3u, 6u, 7u}) ml.choices.push_back({code, LanguageName(code), ""});
    ml.help = "This menu's and the pre-launch menu's language, at once. Auto: the game's Language setting, or the "
              "console's language (Portuguese too).";
    g_items.push_back(ml);

    Item lang;
    lang.label = "Language";
    lang.get = [](const Settings& s) { return s.language; };
    lang.set = [](Settings& s, uint32_t v) { s.language = v; };
    lang.next_start = true;
    lang.choices = {{0, std::string("Auto (") + LanguageName(g_console_language) + ")", ""}};
    for (uint32_t code : kCodes) lang.choices.push_back({code, LanguageName(code), ""});
    for (Choice& ch : lang.choices) {
        uint32_t code = ch.value ? ch.value : g_console_language;
        if (CurrentSettings().voices == 0 && !on(code))
            ch.note = std::string("Your copy of the game has no ") + EnglishName(code) + " voices: Voices on Auto speaks " +
                      EnglishName(sm2::VoicesFor(code, 0)) + ".";
    }
    lang.help = "The game's menus and subtitles, in any of its five languages. Auto follows the console's language; "
                "one the game doesn't have is English.";
    g_items.push_back(lang);

    Item voices;
    voices.label = "Voices";
    voices.get = [](const Settings& s) { return s.voices; };
    voices.set = [](Settings& s, uint32_t v) { s.voices = v; };
    voices.next_start = true;
    voices.remaster = true;
    voices.func = kFnOtherVoices;
    voices.choices = {{0, std::string("Auto (") + LanguageName(sm2::VoicesFor(text, 0)) + ")", ""}};
    for (uint32_t code : kCodes)
        voices.choices.push_back({code, LanguageName(code),
                                  on(code) ? "" : "Not on your copy (it has " + copy_has + "): they will be " +
                                                      EnglishName(sm2::VoicesFor(text, code)) + "."});
    // (the help's lines and the note's fit the menu's six)
    voices.help = "The language the characters speak, apart from the menus'. Auto: the menus' language if your copy "
                  "has those voices. US disc: English; European discs: French, German and Spanish, or Italian.";
    g_items.push_back(voices);

    Item res;
    res.label = "Resolution";
    res.remaster = true;
    res.func = kFnHigherResolution;
    res.get = [](const Settings& s) { return s.resolution; };
    res.set = [](Settings& s, uint32_t v) { s.resolution = v; };
    res.choices = {{480, "480p (the console's)", ""},
                   {720, "720p", "More work for the graphics chip: if the frame rate drops, raise the GPU clock."},
                   {1080, "1080p (docked)", "Docked, for smoother edges on a TV: much more work for the GPU. In "
                                            "handheld mode it draws 720p."}};
    res.help = "How many pixels the game and its movies are drawn with. 720p fills the handheld screen pixel for "
               "pixel; 1080p, docked, is drawn bigger and shrunk, with smoother edges.";
    g_items.push_back(res);

    Item screen;
    screen.label = "Screen";
    screen.remaster = true;
    screen.func = kFnWideAndSides;
    screen.get = [](const Settings& s) { return uint32_t(s.screen); };
    screen.set = [](Settings& s, uint32_t v) { s.screen = Screen(v); };
    screen.choices = {{uint32_t(Screen::Black), "4:3, black sides", ""},
                      {uint32_t(Screen::Blur), "4:3, blurred sides", ""},
                      {uint32_t(Screen::Web), "4:3, web sides", ""},
                      {uint32_t(Screen::Suit), "4:3, suit sides", ""},  // the web in the suit's colours
                      {uint32_t(Screen::Tv2000), "4:3, 2000s CRT TV",
                       "A TV from the game's own years: silver, with speakers at the sides, the A/V inputs and a "
                       "flat-faced tube."},
                      {uint32_t(Screen::Tv), "4:3, 70s CRT TV",
                       "An old television: a wooden cabinet with its knobs and speaker, the picture with a tube's "
                       "rounded corners and scanlines."},
                      {uint32_t(Screen::Comic), "4:3, comic book pages",
                       "Comic book pages at the sides: panels in black ink, flat colours printed in dots, speed lines and an "
                       "impact burst."},
                      {uint32_t(Screen::Skyline), "4:3, city at night",
                       "New York at night at the sides: the moon, three rows of buildings with lit windows, searchlights and "
                       "the river."},
                      {uint32_t(Screen::Newspaper), "4:3, newspaper pages",
                       "Newspaper pages on a desk: the masthead, headlines, columns of type and a photo of the rooftops."},
                      {uint32_t(Screen::Interface), "4:3, game interface",
                       "A frame in the game's own menus' navy and steel, with cut corners, yellow trim and screws."},
                      {uint32_t(Screen::Wide), "16:9, wide view",
                       "The game's own wide camera: more of the city at the sides, nothing stretched. The HUD and "
                       "menus stay 4:3 in the middle; the letterboxed cutscenes fill the width."},
                      {uint32_t(Screen::WideClose), "16:9, close view",
                       "The game's camera across the width: Spider-Man and the city a third bigger, a little less "
                       "above and below; the HUD and menus a tenth bigger."}};
    screen.help = "The picture keeps its shape: 4:3 with something at the sides, or the game's hidden 16:9 mode "
                  "across the whole screen, wide or close.";
    g_items.push_back(screen);

    Item lb;
    lb.label = "16:9 in 4:3";
    lb.remaster = true;
    lb.func = kFnLetterboxing;
    lb.get = [](const Settings& s) { return uint32_t(s.letterbox); };
    lb.set = [](Settings& s, uint32_t v) { s.letterbox = Letterbox(v); };
    const bool wide_screen = CurrentSettings().screen == Screen::Wide || CurrentSettings().screen == Screen::WideClose;
    const char* lb_wide = wide_screen ? "The Screen setting is 16:9 now: this one works with a 4:3 Screen." : "";
    lb.choices = {{uint32_t(Letterbox::Off), "Off", ""},
                  {uint32_t(Letterbox::Wide), "Wide view",
                   wide_screen ? lb_wide
                               : "The game's 16:9 picture inside the 4:3 one, black above and below: nothing stretched or "
                                 "cut, the HUD and menus in their places."},
                  {uint32_t(Letterbox::Close), "Close view",
                   wide_screen ? lb_wide : "The close 16:9 view letterboxed the same way, the HUD and menus a tenth bigger."}};
    lb.help = "For a 4:3 television showing the middle of the Switch's picture, as the Xbox's Letterbox setting: the "
              "game's 16:9 mode in the 4:3 picture, with any 4:3 Screen choice and resolution.";
    g_items.push_back(lb);

    Item up;
    up.label = "Upscaling";
    up.remaster = true;
    up.func = kFnSharpUpscaling;
    up.get = [](const Settings& s) { return uint32_t(s.sharp); };
    up.set = [](Settings& s, uint32_t v) { s.sharp = v != 0; };
    up.choices = {{0, "Smooth", ""}, {1, "Sharp", ""}};
    up.help = "How the movies and the picture are enlarged to the screen: Sharp keeps more detail (Catmull-Rom), "
              "Smooth is softer, as on a TV.";
    g_items.push_back(up);

    Item crt;
    crt.label = "CRT filter";
    crt.remaster = true;
    crt.func = kFnCrtFilter;
    crt.get = [](const Settings& s) { return uint32_t(s.crt); };
    crt.set = [](Settings& s, uint32_t v) { s.crt = Crt(v); };
    crt.choices = {{uint32_t(Crt::Off), "Off", ""},
                   {uint32_t(Crt::Light), "Light", "Scanlines, the screen's red, green and blue stripes and a soft glow."},
                   {uint32_t(Crt::Strong), "Strong", "Deeper scanlines and stripes, and the tube's curved glass."}};
    crt.help = "The picture as on an old CRT television, with any Screen choice. Goes well with the CRT TV sides.";
    g_items.push_back(crt);

    Item af;
    af.label = "Texture filtering";
    af.remaster = true;
    af.func = kFnTextureFiltering;
    af.get = [](const Settings& s) { return s.anisotropy; };
    af.set = [](Settings& s, uint32_t v) { s.anisotropy = v; };
    af.choices = {{1, "Standard", ""},
                  {4, "Anisotropic 4x", "More work for the graphics chip: if the frame rate drops, go back to Standard."},
                  {8, "Anisotropic 8x", "Much more work for the graphics chip in the city: the frame rate can drop."},
                  {16, "Anisotropic 16x", "Much more work for the graphics chip in the city: the frame rate can drop."}};
    af.help = "Streets, rooftops and building fronts seen at a slant stay sharp in the distance instead of "
              "blurring.";
    g_items.push_back(af);

    Item rum;
    rum.label = "Vibration";
    rum.get = [](const Settings& s) { return uint32_t(s.rumble); };
    rum.set = [](Settings& s, uint32_t v) { s.rumble = Rumble(v); };
    rum.choices = {{uint32_t(Rumble::Off), "Off", ""},
                   {uint32_t(Rumble::Low), "Low", ""},
                   {uint32_t(Rumble::Medium), "Medium", ""},
                   {uint32_t(Rumble::High), "High", ""}};
    rum.help = "The game's rumble on Joy-Con or a Pro Controller (the Switch Lite has none of its own). One the game "
               "leaves on stops after 2 seconds.";
    g_items.push_back(rum);

    Item btn;
    btn.label = "Buttons";
    btn.get = [](const Settings& s) { return uint32_t(s.buttons); };
    btn.set = [](Settings& s, uint32_t v) { s.buttons = Buttons(v); };
    btn.choices = {{uint32_t(Buttons::Xbox), "Xbox layout", ""}, {uint32_t(Buttons::Switch), "Switch layout", ""}};
    btn.help = "Xbox layout: by position, as on the Xbox's controller, so the game's A is the bottom button (the "
               "Switch's B). Switch layout: by letter. Either way the game's button icons show the Switch's button to "
               "press: ZL and ZR for the triggers, + and - for Start and Back.";
    g_items.push_back(btn);


    Item hud;
    hud.label = "HUD";
    hud.remaster = true;
    hud.func = kFnHudButton;
    hud.get = [](const Settings& s) { return uint32_t(s.hud); };
    hud.set = [](Settings& s, uint32_t v) {
        s.hud = v != 0;
        sm2::SetHudHidden(!s.hud);
    };
    hud.choices = {{1, "Shown", ""}, {0, "Hidden", "Health, the map, the prompts and the game's messages are not drawn."}};
    hud.help = "The game's HUD in play. In the game, hold - and press R3 to hide or show it; - and L3 open photo "
               "mode, which hides it too.";
    g_items.push_back(hud);

    Item hs;
    hs.label = "HUD style";
    hs.remaster = true;
    hs.func = kFnHudStyles;
    hs.get = [](const Settings& s) { return uint32_t(s.hud_style); };
    hs.set = [](Settings& s, uint32_t v) { s.hud_style = HudStyle(v); };
    hs.choices = {{uint32_t(HudStyle::Original), "Original", ""},
                  {uint32_t(HudStyle::Game2002), "2002 Game",
                   "The 2002 game's: a portrait with a web-line bar, flat white and red bars."},
                  {uint32_t(HudStyle::Style2002), "2002 Style",
                   "The ring dark grey with the mask in it, a thicker white arc and a darker red one."},
                  {uint32_t(HudStyle::Psp2004), "2004 PSP",
                   "The 2004 PSP game's: the mask in a thin dark ring, a thin white arc, health in green."},
                  {uint32_t(HudStyle::PspStyle2004), "2004 PSP Style", "The game's ring with the mask in it, health in green."},
                  {uint32_t(HudStyle::E3), "E3",
                   "The E3 build's: a silver ring with the emblem in it, a yellow arc inside it, salmon red health."},
                  {uint32_t(HudStyle::Hd), "HD", "The game's own HUD redrawn cleaner and sharper."},
                  {uint32_t(HudStyle::HdAlt), "HD, alternative colour", "The HD HUD with its ring in red."}};
    hs.help = "The HUD's look, as the HUD packs made for the game: made from your copy's own HUD texture when the game "
              "starts, changed at once.";
    g_items.push_back(hs);

    const char* above = "Above the console's own clock: more heat and battery use.";
    Item cpu;
    cpu.label = "CPU clock";
    cpu.get = [](const Settings& s) { return s.cpu_hz; };
    cpu.set = [](Settings& s, uint32_t v) { s.cpu_hz = v; };
    cpu.clock = true;
    cpu.module = 0;
    cpu.choices = {{kClockAuto, "Auto", "The recommended clock for the game: a medium overclock."},
                   {0, "Stock (1020 MHz)", "The console's normal clock: busy places can drop under 30 FPS."},
                   {1224000000, "1224 MHz", "A clock some Switch games use: a little more battery use."},
                   {1428000000, "1428 MHz", above},
                   {1581000000, "1581 MHz", above},
                   {1785000000, "1785 MHz", above}};
    cpu.help = "The game's translated code and the graphics driver run on the CPU. Auto keeps it at 1581 MHz "
               "while the game runs.";
    g_items.push_back(cpu);

    Item gpu;
    gpu.label = "GPU clock";
    gpu.get = [](const Settings& s) { return s.gpu_hz; };
    gpu.set = [](Settings& s, uint32_t v) { s.gpu_hz = v; };
    gpu.clock = true;
    gpu.module = 1;
    const char* hot = docked ? "" : "Above Nintendo's handheld limit: more heat and battery drain.";
    const char* more = docked ? "" : "Above the normal handheld clock: more battery use.";
    const char* low = docked ? "Below the normal docked clock: slower graphics." : "";
    gpu.choices = {{kClockAuto, "Auto", "614.4 MHz in handheld mode, 768 MHz docked."},
                   {0, docked ? "Stock (768 MHz)" : "Stock (307.2 MHz)", ""},
                   {307200000, "307.2 MHz", low},
                   {384000000, "384 MHz", docked ? low : more},
                   {460800000, "460.8 MHz", docked ? low : more},
                   {614400000, "614.4 MHz", docked ? low : hot},
                   {768000000, "768 MHz", hot}};
    gpu.help = "The Switch's graphics chip. 460.8 MHz is the highest clock Nintendo uses in handheld mode.";
    g_items.push_back(gpu);

    Item mem;
    mem.label = "Memory clock";
    mem.get = [](const Settings& s) { return s.mem_hz; };
    mem.set = [](Settings& s, uint32_t v) { s.mem_hz = v; };
    mem.clock = true;
    mem.module = 2;
    mem.choices = {{kClockAuto, "Auto", "The console's own clock."},
                   {0, docked ? "Stock (1600 MHz)" : "Stock (1331.2 MHz)", ""},
                   {1331200000, "1331.2 MHz", docked ? "Slower memory: a lower frame rate in busy places." : ""},
                   {1600000000, "1600 MHz", docked ? "" : "Above the normal handheld clock: more battery use."}};
    mem.help = "1600 MHz is the docked memory clock; Nintendo uses it in handheld mode too.";
    g_items.push_back(mem);

    Item counter;
    counter.label = "Frame-rate counter";
    counter.get = [](const Settings& s) { return uint32_t(s.counter); };
    counter.set = [](Settings& s, uint32_t v) { s.counter = Counter(v); };
    counter.choices = {{uint32_t(Counter::Off), "Off", ""},
                       {uint32_t(Counter::Fps), "FPS", ""},
                       {uint32_t(Counter::Full), "Full", ""}};
    counter.help = "In the top left corner, beside the picture. Full adds the time of a frame, the draw calls, the "
                   "clocks and the memory.";
    g_items.push_back(counter);

    Item vol;
    vol.label = "Sound volume";
    vol.get = [](const Settings& s) { return s.volume; };
    vol.set = [](Settings& s, uint32_t v) { s.volume = v; };
    for (uint32_t pct : {100u, 90u, 80u, 70u, 60u, 50u, 25u, 0u})
        vol.choices.push_back({pct, pct ? std::to_string(pct) + "%" : std::string("Off"), ""});
    vol.help = "The game's sound, music and voices, before the console's own volume.";
    g_items.push_back(vol);

    Item ren;
    ren.label = "Renderer";
    ren.get = [](const Settings& s) { return uint32_t(s.renderer); };
    // choosing deko3d again tries it again after it failed
    ren.set = [](Settings& s, uint32_t v) {
        s.renderer = Renderer(v);
        if (s.renderer == Renderer::Deko3d) s.deko3d_failed = false;
    };
    ren.next_start = true;
    const bool dk_off = CurrentSettings().renderer == Renderer::Deko3d && CurrentSettings().deko3d_failed;
    ren.choices = {{uint32_t(Renderer::Deko3d), dk_off ? "deko3d (OpenGL now)" : "deko3d",
                    dk_off ? "A start on deko3d stopped in its first minute, so OpenGL draws the game. Choose deko3d "
                             "again (move away and back) to try it again."
                           : "Experimental: it may close the port on some consoles."},
                   {uint32_t(Renderer::OpenGl), "OpenGL", "The renderer of 0.4.1 and before, through Mesa."},
                   {uint32_t(Renderer::Cpu), "CPU", "Many times slower: only to see whether a fault in the picture comes from the GPU renderer."}};
    ren.help = "What draws the game. deko3d, the Switch's own API, asks less of the CPU; if a start on it stops early, "
               "the next uses OpenGL. Held at start: ZL OpenGL, R CPU.";
    g_items.push_back(ren);

    Item rt;
    rt.label = "Render thread";
    rt.get = [](const Settings& s) { return uint32_t(s.render_thread); };
    rt.set = [](Settings& s, uint32_t v) { s.render_thread = v != 0; };
    rt.next_start = true;
    rt.choices = {{1, "On", ""}, {0, "Off", "The game then waits for the graphics driver: a lower frame rate."}};
    rt.help = "The GPU renderer's work on a CPU core of its own, beside the game's. Holding ZR while the port starts "
              "turns it off for that start only.";
    g_items.push_back(rt);

    Item log;
    log.label = "Start-up log";
    log.get = [](const Settings& s) { return uint32_t(s.startup_log); };
    log.set = [](Settings& s, uint32_t v) { s.startup_log = v != 0; };
    log.next_start = true;
    log.choices = {{0, "Off", ""}, {1, "On", ""}};
    log.help = "The newest lines of the log on the start screen while the game loads, instead of 'Loading': for "
               "a photo when the game doesn't start.";
    g_items.push_back(log);

    // save states: a slot, and saving or loading it
    auto slot_text = [](uint32_t n) {
        sm2::states::Slot st = sm2::states::Describe(int(n));
        char b[96];
        if (!st.used) {
            std::snprintf(b, sizeof b, "%u: empty", n);
        } else if (!st.usable) {
            std::snprintf(b, sizeof b, "%u: unusable", n);
        } else {
            time_t t = time_t(st.when);
            struct tm tm_ = {};
            localtime_r(&t, &tm_);
            char when[32];
            std::strftime(when, sizeof when, "%m-%d %H:%M", &tm_);
            std::snprintf(b, sizeof b, "%u: %s", n, when);
        }
        return std::string(b);
    };
    Item slot;
    slot.label = "State slot";
    slot.gap = true;
    slot.get = [](const Settings& s) { return s.state_slot; };
    slot.set = [](Settings& s, uint32_t v) { s.state_slot = v; };
    for (uint32_t n = 1; n <= uint32_t(sm2::states::kSlots); n++) slot.choices.push_back({n, slot_text(n), ""});
    slot.help = "Save states, as the Wind Waker HD port's: where Spider-Man stands, his facing and the camera, kept in "
                "one of five slots beside the port (states/), never in the game's saves. A slot loads in the chapter it "
                "was made in.";
    g_items.push_back(slot);

    Item save;
    save.kind = Kind::SaveState;
    save.label = "Save state";
    save.help = "A saves where Spider-Man is now in the chosen slot, over what it had. Only while you play: not in menus, "
                "cutscenes or loading.";
    g_items.push_back(save);

    Item load;
    load.kind = Kind::LoadState;
    load.label = "Load state";
    load.help = "A puts Spider-Man back where the chosen slot was saved, facing the same way, the camera behind him. The "
                "story, your progress and the game's saves stay as they are.";
    g_items.push_back(load);

    Item ach;
    ach.kind = Kind::Achievements;
    ach.label = "Achievements";
    ach.help = "The game's 40 awards and the port's own 14, unlocked as you play: A shows them all. Kept in "
               "sdmc:/config/SpiderMan2Xbox/achievements.txt, for every save on this console.";
    g_items.push_back(ach);

    Item upd;
    upd.kind = Kind::Update;
    upd.label = "Update";
    upd.help = "Asks GitHub for the newest version. A newer one is downloaded from its release (it counts among the "
               "release's downloads), unlocked here with your game's default.xbe and put in place of this .nro. Needs "
               "the internet.";
    g_items.push_back(upd);

    Item restore;
    restore.kind = Kind::Restore;
    restore.label = "Restore recommended settings";
    restore.help = "The console's language and Auto voices, 480p, 4:3 with black sides, smooth upscaling, standard texture "
                   "filtering, medium vibration, the Xbox button layout, the HUD shown, the console's own clocks (no "
                   "overclock), no counter, full volume, OpenGL on its own thread, no start-up log.";
    g_items.push_back(restore);

    Item close;
    close.kind = Kind::Close;
    close.label = "Close";
    close.help = "Settings are saved as you change them, in settings.ini beside the .nro.";
    g_items.push_back(close);
}

// its Remaster function turned off (on the menu before the game's Remaster page)
bool TurnedOff(const Item& it) { return it.func >= 0 && !FunctionOn(CurrentSettings(), RemasterFunction(it.func)); }

int Index(const Item& it) {
    uint32_t v = it.get(it.remaster ? Effective(CurrentSettings()) : CurrentSettings());
    for (size_t i = 0; i < it.choices.size(); i++)
        if (it.choices[i].value == v) return int(i);
    return -1;  // a value written into settings.ini by hand
}

// the settings that act at once
void ApplyClocks() {
    uint32_t cpu, gpu, mem;
    ClocksFor(CurrentSettings(), clocks::Docked(), cpu, gpu, mem);
    clocks::Set(cpu, gpu, mem);
}

void ApplyLive() {
    ApplyClocks();
    ApplyPicture(Effective(CurrentSettings()));
}

void SetIndex(Item& it, int i) {
    i = std::clamp(i, 0, int(it.choices.size()) - 1);
    it.set(CurrentSettings(), it.choices[i].value);
    LOGI("debug menu: %s %s", it.label.c_str(), it.choices[i].text.c_str());
    SaveSettings();
    if (!it.next_start) ApplyLive();
    g_dirty = true;
    // the languages' rows say what the other one gives, the 16:9 in 4:3 row what the Screen allows: made again (it
    // is not used after this)
    if (it.label == "Language" || it.label == "Voices" || it.label == "Menu language" || it.label == "Screen") Build();
}

void Flash(const std::string& s);

void Step(Item& it, int dir, bool wrap) {
    if (it.kind != Kind::Setting || it.choices.empty()) return;
    if (it.mode) {
        Flash("The mode is chosen in the pre-launch menu: quit and start the port again.");
        return;
    }
    if (it.remaster && CurrentMode() == GameMode::Original) {
        Flash("Original Mode keeps the Xbox's own: this is a Remaster Mode setting.");
        return;
    }
    if (TurnedOff(it)) {
        Flash("Turned off on the Remaster page of the menu before the game: turn it on there to change this.");
        return;
    }
    int n = int(it.choices.size()), i = Index(it);
    if (i < 0) i = dir > 0 ? -1 : n;
    int j = wrap ? ((i + dir) % n + n) % n : std::clamp(i + dir, 0, n - 1);
    if (j != i) SetIndex(it, j);
}

void Flash(const std::string& s) {
    g_flash = s;
    g_flash_until = NowMs() + (s.size() > 60 ? 4500 : 2500);
    g_dirty = true;
}

void Close();

void Activate(Item& it) {
    switch (it.kind) {
        case Kind::Setting:
            Step(it, +1, true);
            break;
        case Kind::Achievements:
            g_list = true;
            g_list_top = 0;
            g_dirty = true;
            break;
        case Kind::Update:
            update::Act();
            g_dirty = true;
            break;
        case Kind::SaveState:
        case Kind::LoadState: {
            const bool save = it.kind == Kind::SaveState;
            const int slot = int(CurrentSettings().state_slot);
            if (sm2::states::Pending()) break;
            if (!save && !sm2::states::Describe(slot).used) {
                Flash(text::Format("Slot %d is empty.", slot));
                break;
            }
            sm2::states::Request(save, slot);
            LOGI("debug menu: %s state %d", save ? "save" : "load", slot);
            Flash(text::Format(save ? "Saving to slot %d..." : "Loading slot %d...", slot));
            break;
        }
        case Kind::Restore: {
            Settings keep = CurrentSettings();
            CurrentSettings() = DefaultSettings();
            CurrentSettings().mode = keep.mode;
            CurrentSettings().game_file = keep.game_file;
            CurrentSettings().menu_language = keep.menu_language;
            CurrentSettings().state_slot = keep.state_slot;
            SaveSettings();
            ApplyLive();
            sm2::SetHudHidden(!CurrentSettings().hud);
            LOGI("debug menu: the recommended settings back");
            Flash("The recommended settings are back.");
            Build();
            break;
        }
        case Kind::Close:
            Close();
            break;
    }
}

bool RestartPending() {
    const Settings &a = CurrentSettings(), &b = StartSettings();
    return a.language != b.language || a.renderer != b.renderer || a.render_thread != b.render_thread ||
           a.startup_log != b.startup_log;
}

std::vector<std::string> Wrap(const std::string& s, size_t chars) {
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        std::string word = s.substr(i, j - i);
        std::string trial = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && trial.size() > chars) {
            lines.push_back(cur);
            cur = word;
        } else {
            cur = trial;
        }
        i = j + 1;
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

std::string LiveLine() {
    char b[160];
    std::snprintf(b, sizeof b, text::Tr("Now: %.1f FPS, %.1f ms a frame, %.0f draws"), g_live.fps, g_live.ms,
                  g_live.draws_per_frame);
    return b;
}

// the achievements' list, in the menu's panel: the game's awards first, then the port's
constexpr int kListRows = 12;
void DrawList() {
    namespace ach = sm2::achievements;
    std::vector<ach::Entry> list = ach::List();
    const int row_h = 44, top = 96, h = top + kListRows * row_h + 64;
    // the achievements' own names and descriptions: English or Spanish, as the game's (its two in the port)
    const int lang = text::Current() == text::kEs ? 1 : 0;
    Canvas c;
    c.Reset(kPanelW, uint32_t(h), kPanel);
    c.Rect(0, 0, kPanelW, 4, kRed);
    c.Rect(0, h - 1, kPanelW, h, kLine);
    c.Rect(0, 0, 1, h, kLine);
    c.Rect(kPanelW - 1, 0, kPanelW, h, kLine);
    int x = c.Text(24, 22, Show("ACHIEVEMENTS"), kWhite, 2);
    char b[96];
    std::snprintf(b, sizeof b, text::Tr("%u of %u unlocked"), ach::Unlocked(), ach::Total());
    c.Text(x + 16, 38, Cp437(b), kGray);
    c.Text(24, 62, Show("Up/Down: scroll   Left/Right: a page   B: back"), kGray);
    const int n = int(list.size());
    g_list_top = std::clamp(g_list_top, 0, std::max(0, n - kListRows));
    for (int i = 0; i < kListRows && g_list_top + i < n; i++) {
        const ach::Entry& e = list[size_t(g_list_top + i)];
        const int y = top + i * row_h;
        // its icon on a tile, bordered red (the game's awards) or amber (the port's) once unlocked, grey before
        uint32_t mark = e.info->game_award ? kRed : kAmber;
        icons::DrawTile(c, 24, y, e.info->id, 2, e.unlocked, mark);
        c.Text(74, y + 2, Cp437(lang ? e.info->name[1] : text::Tr(e.info->name[0])), e.unlocked ? kWhite : kDim);
        c.Text(74, y + 21, Cp437(lang ? e.info->desc[1] : text::Tr(e.info->desc[0])), kGray);
        std::string status;
        if (e.unlocked && e.when > 0) {
            time_t t = time_t(e.when);
            struct tm tm_ = {};
            localtime_r(&t, &tm_);
            std::strftime(b, sizeof b, "%Y-%m-%d", &tm_);
            status = b;
        } else if (e.unlocked) {
            status = Show("Unlocked");
        } else if (e.info->goal > 1) {
            std::snprintf(b, sizeof b, "%u / %u", e.progress, e.info->goal);
            status = b;
        }
        if (!status.empty()) c.Text(kPanelW - 28 - TextWidth(status), y + 2, status, e.unlocked ? mark : kGray);
    }
    // more above or below
    if (g_list_top > 0) c.Text(kPanelW - 44, top - 22, "\x1E", kAmber);
    if (g_list_top + kListRows < n) c.Text(kPanelW - 44, top + kListRows * row_h - 4, "\x1F", kAmber);
    c.Rect(20, h - 44, kPanelW - 20, h - 43, kLine);
    const std::string legend = Show("Red: the game's awards. Amber: the port's.");
    c.Text(28, h - 32, legend, kGray);
    const char* combo = "ZL + ZR + -";
    if (28 + TextWidth(legend) + 16 <= kPanelW - 24 - TextWidth(combo)) c.Text(kPanelW - 24 - TextWidth(combo), h - 32, combo, kGray);
    g_panel_h = h;
    g_panel_y = std::max(0, (720 - h) / 2);
    SetOverlay(1, c, g_panel_x, g_panel_y);
    g_dirty = false;
}

// the rows shown at once (the list scrolls past them), and the first of them
constexpr int kRowH = 19, kTop = 88, kHelpLines = 6;
int g_first = 0;

// a row's value as shown
std::string ValueText(const Item& it) {
    if (it.kind == Kind::Setting) {
        int idx = Index(it);
        std::string v = idx >= 0 ? Show(it.choices[idx].text)
                        : it.clock ? MhzText(it.get(CurrentSettings()))
                                   : std::to_string(it.get(CurrentSettings()));
        if (it.module >= 0 && it.get(CurrentSettings()) == kClockAuto) {
            uint32_t hz[3];
            const bool docked = clocks::Docked();
            ClocksFor(CurrentSettings(), docked, hz[0], hz[1], hz[2]);
            // 0: the console's own clock
            const uint32_t stock[3] = {1020000000u, docked ? 768000000u : 307200000u, docked ? 1600000000u : 1331200000u};
            v = Show("Auto (" + MhzText(hz[it.module] ? hz[it.module] : stock[it.module]) + ")");
        }
        return v;
    }
    if (it.kind == Kind::SaveState || it.kind == Kind::LoadState) {
        const int slot = int(CurrentSettings().state_slot);
        if (sm2::states::Pending()) return Show("Working...");
        if (it.kind == Kind::LoadState && !sm2::states::Describe(slot).used) return Cp437(text::Format("Slot %d: empty", slot));
        return Show(it.kind == Kind::SaveState ? "A: save" : "A: load");
    }
    if (it.kind == Kind::Achievements) {
        char v[64];
        std::snprintf(v, sizeof v, text::Tr("%u of %u"), sm2::achievements::Unlocked(), sm2::achievements::Total());
        return Cp437(v);
    }
    if (it.kind == Kind::Update) return Show(update::RowText());
    return "";
}

void Draw() {
    if (g_list) {
        DrawList();
        return;
    }
    const int n = int(g_items.size());
    // as many rows as fit with the help below them; the list scrolls to keep the chosen one in sight
    const int fixed = kTop + 16 + kHelpLines * 20 + 56;
    int visible = n, gaps = 0;
    for (int i = 1; i < n; i++)
        if (g_items[i].gap || (g_items[i].kind != Kind::Setting && g_items[i - 1].kind == Kind::Setting)) gaps++;
    while (visible > 1 && fixed + visible * kRowH + gaps * 12 > 720) visible--;
    if (g_sel < g_first) g_first = g_sel;
    if (g_sel >= g_first + visible) g_first = g_sel - visible + 1;
    g_first = std::clamp(g_first, 0, std::max(0, n - visible));
    int shown_gaps = 0;
    for (int i = g_first + 1; i < g_first + visible && i < n; i++)
        if (g_items[i].gap || (g_items[i].kind != Kind::Setting && g_items[i - 1].kind == Kind::Setting)) shown_gaps++;
    const int help_y0 = kTop + visible * kRowH + shown_gaps * 12 + 16;
    const int h = help_y0 + kHelpLines * 20 + 56;
    Canvas c;
    c.Reset(kPanelW, uint32_t(h), kPanel);
    c.Rect(0, 0, kPanelW, 4, kRed);
    c.Rect(0, h - 1, kPanelW, h, kLine);
    c.Rect(0, 0, 1, h, kLine);
    c.Rect(kPanelW - 1, 0, kPanelW, h, kLine);
    int x = c.Text(24, 22, Show("PORT SETTINGS"), kWhite, 2);
    c.Text(x + 16, 38, Show("debug menu"), kGray);
    c.Text(24, 62, Show("Up/Down: choose   Left/Right, A: change   B: close"), kGray);

    const int label_x = 28;
    const int value_mid = 690, value_half = 200;
    g_value_x0 = g_panel_x + value_mid - value_half - 24;
    g_value_mid = g_panel_x + value_mid;
    g_rows.assign(n, Row{});
    const bool clocks_ok = clocks::Supported();
    int y = kTop;
    for (int i = g_first; i < n && i < g_first + visible; i++) {
        const Item& it = g_items[i];
        if (i > g_first && (it.gap || (it.kind != Kind::Setting && g_items[i - 1].kind == Kind::Setting))) {
            c.Rect(20, y + 4, kPanelW - 20, y + 5, kLine);
            y += 12;
        }
        int y0 = y, y1 = y + kRowH - 2;
        g_rows[i] = {y0, y1};  // moved onto the screen below
        bool sel = i == g_sel;
        if (sel) {
            c.Rect(12, y0, kPanelW - 12, y1, kRedBand);
            c.Rect(12, y0, 17, y1, kRed);
        }
        int ty = y0 + (kRowH - 2 - 16) / 2;
        int lx = c.Text(label_x, ty, Show(it.label), sel ? kWhite : kDim);
        // the row's tag after its name, when it fits before the value's arrows
        const char* tag = it.remaster && CurrentMode() == GameMode::Original ? "Remaster Mode"
                          : TurnedOff(it)                                   ? "turned off"
                          : it.next_start                                   ? "next start"
                          : it.clock && !clocks_ok                          ? "not here"
                                                                            : nullptr;
        if (tag) {
            std::string t = Show(tag);
            if (lx + 16 + TextWidth(t) <= value_mid - value_half - 12) c.Text(lx + 16, ty, t, kGray);
            else if (lx + 16 + 16 <= value_mid - value_half - 12) c.Text(lx + 16, ty, "*", kGray);
        }
        std::string v = ValueText(it);
        if (int(v.size()) * 16 > 2 * value_half - 40) v = v.substr(0, size_t((2 * value_half - 40) / 16 - 1)) + ".";
        if (it.kind == Kind::Setting) {
            int idx = Index(it);
            const bool locked = it.mode || (it.remaster && CurrentMode() == GameMode::Original) || TurnedOff(it);
            c.Text(value_mid - TextWidth(v) / 2, ty, v, (it.clock && !clocks_ok) || locked ? kGray : kWhite);
            if (sel) {
                c.Text(value_mid - value_half - 8, ty, "<", idx != 0 && !locked ? kAmber : kGray);
                c.Text(value_mid + value_half - 8, ty, ">", idx != int(it.choices.size()) - 1 && !locked ? kAmber : kGray);
            }
        } else if (it.kind == Kind::Achievements) {
            c.Text(value_mid - TextWidth(v) / 2, ty, v, kAmber);
        } else if (it.kind == Kind::SaveState || it.kind == Kind::LoadState) {
            const bool empty = it.kind == Kind::LoadState && !sm2::states::Describe(int(CurrentSettings().state_slot)).used;
            c.Text(value_mid - TextWidth(v) / 2, ty, v, empty ? kGray : sel ? kAmber : kWhite);
        } else if (it.kind == Kind::Update) {
            update::State st = update::Current();
            c.Text(value_mid - TextWidth(v) / 2, ty, v,
                   st == update::State::Off ? kGray : st == update::State::Available || st == update::State::Installed ? kAmber : kWhite);
        }
        y += kRowH;
    }
    // more above or below
    if (g_first > 0) c.Text(kPanelW - 40, kTop - 20, "\x1E", kAmber);
    if (g_first + visible < n) c.Text(kPanelW - 40, y - 2, "\x1F", kAmber);

    // the chosen row's help, then what its value costs
    const Item& cur = g_items[g_sel];
    std::vector<std::pair<std::string, uint32_t>> help;
    std::string text = text::Message(cur.help);
    if (cur.kind == Kind::Setting && !cur.mode) {
        uint32_t def = cur.get(DefaultSettings());
        for (const Choice& ch : cur.choices)
            if (ch.value == def && cur.label != "State slot")
                text += " " + text::Format("Recommended: %s.", text::Message(ch.text).c_str());
    }
    // the chosen slot: when it was saved, in which chapter
    if (cur.label == "State slot" || cur.kind == Kind::SaveState || cur.kind == Kind::LoadState) {
        const int slot = int(CurrentSettings().state_slot);
        sm2::states::Slot st = sm2::states::Describe(slot);
        if (st.used && st.usable) {
            time_t t = time_t(st.when);
            struct tm tm_ = {};
            localtime_r(&t, &tm_);
            char when[32];
            std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", &tm_);
            text += " " + text::Format("Slot %d: saved %s, in chapter %d of the story.", slot, when, st.chapter);
        }
    }
    if (cur.remaster && CurrentMode() == GameMode::Original)
        text += " " + text::Message("Original Mode keeps the Xbox's own; this setting is kept for Remaster Mode.");
    else if (TurnedOff(cur))
        text += " " + text::Message("Turned off on the Remaster page of the menu before the game: as on the Xbox until it is on again.");
    const size_t chars = (kPanelW - 2 * label_x) / 16;
    for (auto& l : Wrap(Cp437(text), chars)) help.push_back({l, kDim});
    if (cur.kind == Kind::Update)
        for (auto& l : Wrap(Show(update::HelpText()), chars)) help.push_back({l, kOrange});
    if (cur.kind == Kind::Setting) {
        int idx = Index(cur);
        if (idx >= 0 && !cur.choices[idx].note.empty())
            for (auto& l : Wrap(Show(cur.choices[idx].note), chars)) help.push_back({l, kOrange});
        if (cur.clock && !clocks_ok) help.push_back({Show("The clocks can't be set here."), kGray});
    }
    if (NowMs() < g_flash_until)
        help.push_back({Show(g_flash), kWhite});
    else if (RestartPending())
        help.push_back({Show("The \"next start\" settings apply when the port starts again."), kOrange});
    // the flash always shows: the help gives it its last line
    if (help.size() > size_t(kHelpLines) && NowMs() < g_flash_until) help.erase(help.begin() + (kHelpLines - 1), help.end() - 1);
    for (size_t i = 0; i < help.size() && i < size_t(kHelpLines); i++)
        c.Text(label_x, help_y0 + int(i) * 20, help[i].first, help[i].second);

    c.Rect(20, h - 44, kPanelW - 20, h - 43, kLine);
    const std::string live = Cp437(LiveLine());
    c.Text(label_x, h - 32, live, kGray);
    // the menu's buttons at the right, when the line leaves room for them (longer in some languages)
    const char* combo = "ZL + ZR + -";
    if (label_x + TextWidth(live) + 16 <= kPanelW - 24 - TextWidth(combo)) c.Text(kPanelW - 24 - TextWidth(combo), h - 32, combo, kGray);

    g_panel_h = h;
    g_panel_y = std::max(0, (720 - h) / 2);
    for (Row& r : g_rows) r.y0 += g_panel_y, r.y1 += g_panel_y;
    SetOverlay(1, c, g_panel_x, g_panel_y);
    g_dirty = false;
}

void Open() {
    if (g_open) return;
    Build();
    g_sel = std::clamp(g_sel, 0, int(g_items.size()) - 1);
    for (auto& r : g_rep) r = Repeat{};
    g_touching = false;
    g_open = true;
    g_dirty = true;
    LOGI("debug menu: open");
}

void Close() {
    if (!g_open) return;
    g_open = false;
    g_list = false;
    g_block = true;  // until the buttons are let go
    SetOverlay(1, Canvas{}, 0, 0);
    LOGI("debug menu: closed");
}

void UpdateLive(uint64_t now) {
    if (now < g_next_live) return;
    g_next_live = now + 500;
    uint64_t frames = g_stats.frames.load(std::memory_order_relaxed), draws = g_stats.draws.load(std::memory_order_relaxed);
    if (g_live.at) {
        double s = (now - g_live.at) / 1000.0;
        uint64_t f = frames - g_live.frames;
        g_live.fps = f / s;
        g_live.ms = f ? s * 1000.0 / f : 0;
        g_live.draws_per_frame = f ? double(draws - g_live.draws) / f : 0;
    }
    g_live.at = now;
    g_live.frames = frames;
    g_live.draws = draws;
    // the clock services are opened only when something shows the clocks
    Counter mode = CurrentSettings().counter;
    if (g_open || mode == Counter::Full) g_live.clocks = clocks::Get(g_live.cpu, g_live.gpu, g_live.mem);
    u64 total = 0, used = 0;
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    g_live.used_mb = used >> 20;
    g_live.total_mb = total >> 20;
    if (g_open) g_dirty = true;

    // the counter, in the black bar left of the picture
    if (mode == Counter::Off) {
        SetOverlay(0, Canvas{}, 0, 0);
        return;
    }
    std::vector<std::string> lines;
    char b[32];
    std::snprintf(b, sizeof b, "%.1f FPS", g_live.fps);
    lines.push_back(b);
    if (mode == Counter::Full) {
        std::snprintf(b, sizeof b, "%.1f ms", g_live.ms);
        lines.push_back(b);
        std::snprintf(b, sizeof b, "%.0f draws", g_live.draws_per_frame);
        lines.push_back(b);
        if (g_live.clocks) {
            std::snprintf(b, sizeof b, "CPU %u", g_live.cpu / 1000000);
            lines.push_back(b);
            std::snprintf(b, sizeof b, "GPU %u", g_live.gpu / 1000000);
            lines.push_back(b);
            std::snprintf(b, sizeof b, "MEM %u", g_live.mem / 1000000);
            lines.push_back(b);
        }
        std::snprintf(b, sizeof b, "RAM %lluM", (unsigned long long)g_live.used_mb);
        lines.push_back(b);
    }
    Canvas c;
    c.Reset(152, uint32_t(lines.size() * 20 + 8), 0xA0000000u);
    uint32_t colour = g_live.fps >= 29.0 ? 0xFF60FF60u : g_live.fps >= 20.0 ? kAmber : 0xFF4040FFu;
    for (size_t i = 0; i < lines.size(); i++) c.Text(4, 4 + int(i) * 20, lines[i], i == 0 ? colour : kWhite);
    SetOverlay(0, c, 4, 4);
}

}  // namespace

void SetConsoleLanguage(uint32_t code) { g_console_language = code; }

void ApplyPicture(const Settings& s) {
    g_volume.store(s.volume / 100.0f, std::memory_order_relaxed);
    g_resolution.store(s.resolution, std::memory_order_relaxed);
    g_screen.store(int(s.screen), std::memory_order_relaxed);
    g_sharp.store(s.sharp, std::memory_order_relaxed);
    g_anisotropy.store(s.anisotropy, std::memory_order_relaxed);
    g_crt.store(int(s.crt), std::memory_order_relaxed);
    g_letterbox.store(int(s.letterbox), std::memory_order_relaxed);
    sm2::hud_style::Set(int(s.hud_style));
    g_buttons.store(int(s.buttons), std::memory_order_relaxed);
    sm2::button_icons::SetLayout(int(s.buttons));
    sm2::SetFunctions(FunctionOn(s, kFnPhotoMode), FunctionOn(s, kFnHudButton), FunctionOn(s, kFnAchievements));
    sm2::SetControlsPage(FunctionOn(s, kFnControlsPage));
    sm2::SetHudHidden(!s.hud);
}

bool IsOpen() { return g_open; }

bool Blocking(bool& hide_back) {
    hide_back = g_combo.load(std::memory_order_relaxed);
    return g_open.load(std::memory_order_relaxed) || g_block.load(std::memory_order_relaxed);
}

void Update() {
    static PadState pad;
    static bool init = false;
    if (!init) {
        padInitializeDefault(&pad);
        hidInitializeTouchScreen();
        init = true;
        ApplyLive();
    }
    padUpdate(&pad);
    uint64_t held = padGetButtons(&pad), down = padGetButtonsDown(&pad), now = NowMs();
    const uint64_t combo = HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Minus;
    g_combo = (held & (HidNpadButton_ZL | HidNpadButton_ZR)) == (HidNpadButton_ZL | HidNpadButton_ZR);
    // the stick's directions count as buttons in libnx: only real buttons keep the game's pad empty
    const uint64_t sticks = HidNpadButton_StickLLeft | HidNpadButton_StickLUp | HidNpadButton_StickLRight |
                            HidNpadButton_StickLDown | HidNpadButton_StickRLeft | HidNpadButton_StickRUp |
                            HidNpadButton_StickRRight | HidNpadButton_StickRDown;
    if (g_block && !(held & ~sticks)) g_block = false;
    // docking changes what Auto asks of the GPU
    static bool docked = clocks::Docked();
    if (clocks::Docked() != docked) {
        docked = !docked;
        ApplyClocks();
    }
    clocks::Tick();
    UpdateLive(now);
    // a save state done on the game's thread: what happened, and the slot's new time
    int state_slot = 0;
    switch (sm2::states::TakeResult(state_slot)) {
        case sm2::states::Result::None: break;
        case sm2::states::Result::Saved:
            Flash(text::Format("Saved in slot %d.", state_slot));
            if (g_open) Build();
            break;
        case sm2::states::Result::Loaded: Flash(text::Format("Slot %d loaded.", state_slot)); break;
        case sm2::states::Result::Empty: Flash(text::Format("Slot %d is empty.", state_slot)); break;
        case sm2::states::Result::NotInPlay:
            Flash("Only while you play: not in menus, cutscenes or loading. Close the menu, play, and try again.");
            break;
        case sm2::states::Result::OtherChapter:
            Flash(text::Format("Slot %d was saved in another chapter of the story: it loads in that one.", state_slot));
            break;
        case sm2::states::Result::Incompatible:
            Flash(text::Format("Slot %d was made by another game or version: not loaded.", state_slot));
            break;
        case sm2::states::Result::Failed: Flash(text::Format("Slot %d could not be written to the SD card.", state_slot)); break;
    }
    // the update's progress
    static uint32_t update_seen = 0;
    if (update::Changes() != update_seen) {
        update_seen = update::Changes();
        g_dirty = true;
    }
    rumble::Update(g_open || g_block || appletGetFocusState() != AppletFocusState_InFocus);

    bool combo_now = (held & combo) == combo && (down & combo);
    if (!g_open) {
        if (combo_now) Open();
    } else if (combo_now) {
        Close();
    } else if (g_list) {
        // the achievements: Up/Down a row, Left/Right a page, B or + back to the settings
        HidAnalogStickState l = padGetStickPos(&pad, 0);
        const int t = 20000;
        bool dir[4] = {(held & HidNpadButton_Up) || l.y > t, (held & HidNpadButton_Down) || l.y < -t,
                       (held & HidNpadButton_Left) || l.x < -t, (held & HidNpadButton_Right) || l.x > t};
        if (g_rep[0].Fire(dir[0], now)) g_list_top--, g_dirty = true;
        if (g_rep[1].Fire(dir[1], now)) g_list_top++, g_dirty = true;
        if (g_rep[2].Fire(dir[2], now)) g_list_top -= kListRows, g_dirty = true;
        if (g_rep[3].Fire(dir[3], now)) g_list_top += kListRows, g_dirty = true;
        if (down & (HidNpadButton_B | HidNpadButton_Plus)) g_list = false, g_dirty = true;
        HidTouchScreenState touch = {};
        bool touched = hidGetTouchScreenStates(&touch, 1) && touch.count > 0;
        if (touched && !g_touching) g_touching = true;
        else if (!touched && g_touching) g_touching = false, g_list = false, g_dirty = true;
    } else if (down & (HidNpadButton_B | HidNpadButton_Plus)) {
        Close();
    } else {
        const int n = int(g_items.size());
        HidAnalogStickState l = padGetStickPos(&pad, 0);
        const int t = 20000;
        bool dir[4] = {(held & HidNpadButton_Up) || l.y > t, (held & HidNpadButton_Down) || l.y < -t,
                       (held & HidNpadButton_Left) || l.x < -t, (held & HidNpadButton_Right) || l.x > t};
        if (g_rep[0].Fire(dir[0], now)) g_sel = (g_sel + n - 1) % n, g_dirty = true;
        if (g_rep[1].Fire(dir[1], now)) g_sel = (g_sel + 1) % n, g_dirty = true;
        if (g_rep[2].Fire(dir[2], now)) Step(g_items[g_sel], -1, false);
        if (g_rep[3].Fire(dir[3], now)) Step(g_items[g_sel], +1, false);
        if (down & HidNpadButton_A) Activate(g_items[g_sel]);

        // the touch screen: a row picks it, the left or right half of a value steps it, outside closes
        HidTouchScreenState touch = {};
        bool touched = hidGetTouchScreenStates(&touch, 1) && touch.count > 0;
        if (g_open && touched && !g_touching) {
            g_touching = true;
            g_touch_x = int(touch.touches[0].x);
            g_touch_y = int(touch.touches[0].y);
        } else if (g_open && !touched && g_touching) {
            g_touching = false;
            int x = g_touch_x, y = g_touch_y;
            if (x < g_panel_x || x >= g_panel_x + kPanelW || y < g_panel_y || y >= g_panel_y + g_panel_h) {
                Close();
            } else {
                for (int i = 0; i < int(g_rows.size()) && i < n; i++) {
                    if (y < g_rows[i].y0 || y >= g_rows[i].y1) continue;
                    g_sel = i;
                    g_dirty = true;
                    Item& it = g_items[i];
                    if (it.kind != Kind::Setting)
                        Activate(it);
                    else if (x >= g_value_x0)
                        Step(it, x < g_value_mid ? -1 : +1, false);
                    break;
                }
            }
        }
        if (g_flash_until && now >= g_flash_until) g_flash_until = 0, g_dirty = true;
    }
    if (g_open && g_dirty) Draw();
}

}  // namespace sw::menu
