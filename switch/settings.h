#pragma once
#include <cstdint>
#include <string>

// The port's own settings, changed in the debug menu (ZL + ZR + -) and kept in settings.ini beside the .nro.
namespace sw {

enum class Counter { Off, Fps, Full };
// the picture on the screen: 4:3 with black, blurred or web sides, or the game's own 16:9 across it
// (Suit, the web in Spider-Man's suit colours, Tv, a 70s CRT television, and Tv2000, a 2000s one, came later: the
// values are kept). Wide: 16:9 with 4:3's height and more at the sides; WideClose: 16:9 with 4:3's width, closer, and
// the HUD a tenth bigger
// (new ones at the end: the values are the debug menu's and the renderer's)
enum class Screen { Black, Blur, Web, Wide, Suit, Tv, Tv2000, WideClose, Comic, Skyline, Newspaper, Interface };
// the game's 16:9 picture inside the 4:3 one, letterboxed (black above and below), for a 4:3 television showing the
// middle of the Switch's picture: as the Xbox's own Letterbox setting did. Off, the wide view, or the close one
enum class Letterbox { Off, Wide, Close };
// the HUD's look in play: the game's own, or one of the styles of SM2 Enhanced's video, made at the start from the
// player's copy's own HUD texture (src/game/hud_style.cpp)
enum class HudStyle { Original, Game2002, Style2002, Psp2004, PspStyle2004, E3, Hd, HdAlt };
enum class Rumble { Off, Low, Medium, High };
// the CRT filter over the picture: off, light, or strong (curved glass too)
enum class Crt { Off, Light, Strong };
// the face buttons: by position, as on the Xbox's controller (the game's A is the Switch's B, the bottom one), or by
// letter, as printed on the Switch's (the game's A is the Switch's A)
enum class Buttons { Xbox, Switch };
// what draws the game: deko3d (the Switch's own graphics API, through gl/dk_gl.cpp), OpenGL through Mesa, or the CPU
enum class Renderer { Cpu, OpenGl, Deko3d };
// chosen in the pre-launch menu (switch/launcher) at every start: Original, the game as it was released on the Xbox,
// none of the port's additions; Remaster, with them (photo mode, the HUD button, achievements, the picture settings)
enum class GameMode { Original, Remaster };
// Remaster Mode's functions, each on or off on its own (the menu before the game's Remaster page): one turned off
// is as in Original Mode, the others staying. A function's own settings (which resolution, which sides...) are kept
// for when it is on again
enum RemasterFunction : uint32_t {
    kFnPhotoMode,         // - and L3
    kFnHudButton,         // - and R3; off, the HUD always shown
    kFnAchievements,      // unlocking them; those unlocked stay
    kFnHudStyles,         // off, the game's own HUD
    kFnHigherResolution,  // off, 480p
    kFnWideAndSides,      // 16:9 and the decorated 4:3 sides; off, 4:3 with black sides
    kFnLetterboxing,      // 16:9 in 4:3; off, the 4:3 picture
    kFnSharpUpscaling,    // off, smooth
    kFnCrtFilter,         // off, none
    kFnTextureFiltering,  // anisotropic; off, the standard
    kFnOtherVoices,       // the Voices setting; off, the voices of the text's language (Auto)
    kFnControlsPage,      // - on the pause screen shows the controls; off, - is the game's there
    kRemasterFunctions
};
constexpr uint32_t kAllRemasterFunctions = (1u << kRemasterFunctions) - 1;
// a clock setting: 0 the system's own clock, kClockAuto the port's choice for the game (ClocksFor), else Hz
constexpr uint32_t kClockAuto = 0xFFFFFFFFu;

struct Settings {
    uint32_t language = 0;     // 0 the console's; else the game's language code: 1 English, 3 German, 4 French,
                               // 5 Spanish, 6 Italian (the next start)
    uint32_t voices = 0;       // the voices' language, 0 Auto (the language's when the copy has its voices), else a
                               // code as language's (the next start)
    uint32_t resolution = 480; // the picture drawn this many pixels tall: 480 as the console, 720, 1080
    Screen screen = Screen::Black;
    Letterbox letterbox = Letterbox::Off;  // with a 4:3 Screen: the game's 16:9 picture letterboxed in it
    HudStyle hud_style = HudStyle::Original;
    bool sharp = false;        // the picture and the movies enlarged with a sharper filter
    Crt crt = Crt::Off;        // a CRT television's look over the picture
    uint32_t anisotropy = 1;   // textures' anisotropic filtering: 1 none, 2, 4, 8, 16
    Rumble rumble = Rumble::Medium;
    Buttons buttons = Buttons::Xbox;
    uint32_t cpu_hz = 0;       // 0 the system's own clock (no overclock until the player chooses one), kClockAuto
    uint32_t gpu_hz = 0;       // the port's choice for the game, else Hz
    uint32_t mem_hz = 0;
    Counter counter = Counter::Off;
    uint32_t volume = 100;     // percent of the game's sound
    Renderer renderer = Renderer::OpenGl;  // the next start (deko3d, still experimental, only when chosen)
    bool deko3d_failed = false;  // deko3d did not get through its first minute: OpenGL until deko3d is chosen again
    bool hud = true;             // the game's HUD in play (- and R3 change it)
    bool render_thread = true; // the GPU renderer on a thread of its own (the next start)
    bool startup_log = false;  // the newest log lines on screen while the game starts (the next start)
    GameMode mode = GameMode::Remaster;  // the one chosen last, where the pre-launch menu starts
    std::string game_file;     // the copy of the game chosen in the pre-launch menu (its file or folder name)
    uint32_t menu_language = 0;  // the port's menus (the debug menu, the pre-launch menu): 0 Auto (the Language
                                 // setting's, or the console's: Portuguese too), else 1 English, 3 German, 4 French,
                                 // 5 Spanish, 6 Italian, 7 Portuguese (the Xbox's codes)
    uint32_t state_slot = 1;     // the debug menu's save state slot, 1 to kStateSlots
    uint32_t remaster_off = 0;   // the Remaster functions turned off: 1 << RemasterFunction each
};
inline bool FunctionOn(const Settings& s, RemasterFunction f) { return !(s.remaster_off >> f & 1); }
inline void SetFunction(Settings& s, RemasterFunction f, bool on) {
    s.remaster_off = on ? s.remaster_off & ~(1u << f) : s.remaster_off | 1u << f;
}
constexpr uint32_t kStateSlots = 8;

// the recommended ones
Settings DefaultSettings();
// the mode this start plays in (the pre-launch menu sets it): Original Mode keeps the Xbox's picture whatever the
// settings say, without changing them, so the two modes keep their own
void SetGameMode(GameMode mode);
GameMode CurrentMode();
// the settings as the game uses them in the current mode: in Original Mode 480p, 4:3 with black sides, smooth
// upscaling, no CRT filter, standard texture filtering, the HUD shown and the voices of the text's language, every
// Remaster function off; in Remaster Mode, so for the functions turned off (WithFunctions)
Settings Effective(const Settings& s);
// the settings with the Remaster functions turned off as Original Mode has them, whatever the mode
Settings WithFunctions(const Settings& s);
// the clocks the settings ask for now, in Hz (0 the system's): Auto, the recommended overclock, is a medium one (as
// Pepperland's): 1581 MHz CPU, 614.4 MHz GPU in handheld mode (768 MHz, the console's own, docked) and the console's
// own memory clock. The system's own clocks are the default: the port overclocks only when the player chooses it
void ClocksFor(const Settings& s, bool docked, uint32_t& cpu_hz, uint32_t& gpu_hz, uint32_t& mem_hz);
// what the menu shows and changes, and what this run started with
Settings& CurrentSettings();
const Settings& StartSettings();
// the pre-launch menu's choices become what this run starts with
void StartWithCurrentSettings();
// settings.ini in the current folder; missing or unreadable values keep their defaults
void LoadSettings();
void SaveSettings();

}  // namespace sw
