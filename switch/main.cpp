// Nintendo Switch entry: checks the launch mode and finds the game, then boots the recompiled image.
// Layout on the SD card (the folder of this .nro):
//   SpiderMan2Xbox.nro
//   game/                                the player's own copy, one of:
//     a disc image                         .iso .xiso .cci .cso, whole or split (name.1.iso, name.2.iso, ...)
//     default.xbe and data/...             the disc's files
//   save/progress/                       the game's saves (the Xbox's E:\UDATA\<title>), made on the first run
//   save/data/                           the game's own data on the Xbox's hard disk (E:\TDATA\<title>)
//   cache/                               the rest of the Xbox's hard disk and the shader list: safe to delete
//   logs/                                sm2_NNN.log, what to send back when something goes wrong
//   settings.ini                         the debug menu's settings (ZL + ZR + -)
//   states/                              the debug menu's save states (slot1.sm2s to slot5.sm2s)
// and a copy of save/ in sdmc:/config/SpiderMan2Xbox/save/, kept up to date (switch/saves)
#include <switch.h>

#include <unistd.h>

#include <chrono>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "game/achievements.h"
#include "game/features.h"
#include "game/language.h"
#include "gpu/backend.h"
#include "image_symbols.h"
#include "kernel/game_source.h"
#include "kernel/kernel.h"
#include "switch/clocks.h"
#include "switch/folders.h"
#include "switch/controls_page.h"
#include "switch/game_art.h"
#include "switch/launcher.h"
#include "switch/port_text.h"
#include "switch/notices.h"
#include "switch/menu.h"
#include "switch/rumble.h"
#include "switch/saves.h"
#include "switch/screen.h"
#include "switch/settings.h"
#include "switch/state.h"
#include "switch/update.h"

namespace fs = std::filesystem;

extern const char kImageSha1[];
extern const char kImageCode[];  // the SHA-1 of its game code (xbe/code.h), which other editions may share
// the patches that make other editions' default.xbe into it (switch/build.sh, from assets/editions)
struct EditionBlob {
    const uint8_t* data;
    size_t size;
};
extern const EditionBlob kEditionPatches[];
extern const size_t kEditionPatchCount;
// from the VERSION file, through switch/build.sh
#ifndef SM2NX_VERSION
#define SM2NX_VERSION "dev"
#endif
constexpr const char* kVersion = SM2NX_VERSION;

namespace {

// a message on the screen until + is pressed
[[noreturn]] void Fail(const char* title, const std::string& detail) {
    sw::Message(title, detail, "Press + to go back to the Homebrew Menu.");
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        sw::Pump();
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        svcSleepThread(16'000'000);
    }
    logx::Sync();
    sw::clocks::Exit();
    sw::Close();
    std::exit(1);
}

// a question on the screen: A goes on, + goes back to the Homebrew Menu
bool Ask(const char* title, const std::string& detail) {
    sw::Message(title, detail, "Press A to start it anyway, + to go back to the Homebrew Menu.");
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        sw::Pump();
        padUpdate(&pad);
        uint64_t down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_A) return true;
        if (down & HidNpadButton_Plus) break;
        svcSleepThread(16'000'000);
    }
    logx::Sync();
    sw::clocks::Exit();
    sw::Close();
    std::exit(1);
}

// the console's language as the game's code (XC_LANGUAGE: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian),
// 0 for one the game doesn't have; menus the same with Portuguese (7), which the port's menus have
uint32_t ConsoleLanguage(std::string& name, uint32_t& menus) {
    uint32_t code = 0;
    menus = 0;
    name = "unknown";
    if (R_FAILED(setInitialize())) return code;
    u64 lc = 0;
    SetLanguage lang;
    if (R_SUCCEEDED(setGetSystemLanguage(&lc)) && R_SUCCEEDED(setMakeLanguage(lc, &lang))) {
        name.assign(reinterpret_cast<const char*>(&lc), strnlen(reinterpret_cast<const char*>(&lc), 8));
        switch (lang) {
            case SetLanguage_ENUS:
            case SetLanguage_ENGB: code = 1; break;
            case SetLanguage_FR:
            case SetLanguage_FRCA: code = 4; break;
            case SetLanguage_DE: code = 3; break;
            case SetLanguage_IT: code = 6; break;
            case SetLanguage_ES:
            case SetLanguage_ES419: code = 5; break;
            default: break;
        }
        menus = code;
        if (lang == SetLanguage_PT || lang == SetLanguage_PTBR) menus = 7;
    }
    setExit();
    return code;
}

// buttons held as the program starts (the pad needs a few updates to report them)
uint64_t HeldAtStart() {
    PadState pad;
    padInitializeDefault(&pad);
    uint64_t held = 0;
    for (int i = 0; i < 6; i++) {
        padUpdate(&pad);
        held |= padGetButtons(&pad);
        svcSleepThread(16'000'000);
    }
    return held;
}

// the game's own menu art for the pre-launch menu, from the copy's pack (data/packs/amalga_xb.pak)
bool LoadArt(const kernel::GameCopy& copy, sw::art::Art& art) {
    const uint64_t t0 = armTicksToNs(armGetSystemTick());
    std::string why;
    bool ok = false;
    if (copy.disc) {
        const kernel::Disc& disc = *copy.disc;
        const kernel::Disc::Entry* e = disc.Find("data\\packs\\amalga_xb.pak");
        if (!e) why = "no data\\packs\\amalga_xb.pak on the disc";
        else
            ok = sw::art::Load([&](uint64_t pos, void* out, uint32_t len) { return disc.Read(*e, pos, out, len) == len; },
                               e->size, art, why);
    } else {
        std::string path = (copy.folder / "data" / "packs" / "amalga_xb.pak").string();
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) why = "no " + path;
        else {
            std::fseek(f, 0, SEEK_END);
            long size = std::ftell(f);
            ok = sw::art::Load([&](uint64_t pos, void* out, uint32_t len) {
                return std::fseek(f, long(pos), SEEK_SET) == 0 && std::fread(out, 1, len, f) == len;
            }, uint64_t(size), art, why);
            std::fclose(f);
        }
    }
    const uint64_t ms = (armTicksToNs(armGetSystemTick()) - t0) / 1000000;
    if (ok) LOGI("launcher: the game's menu art read from %s in %llu ms", copy.name.c_str(), (unsigned long long)ms);
    else LOGW("launcher: the game's menu art not read from %s (%s): the console's font instead", copy.name.c_str(), why.c_str());
    return ok;
}

std::string Folder(const char* argv0) {
    std::string p = argv0 ? argv0 : "";
    size_t slash = p.rfind('/');
    if (slash == std::string::npos) return "sdmc:/switch/SpiderMan2Xbox";
    return p.substr(0, slash);
}

}  // namespace

int main(int argc, char** argv) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    std::string dir = Folder(argc > 0 ? argv[0] : nullptr);
    sw::update::SetNro(argc > 0 && argv[0] ? argv[0] : "");
    chdir(dir.c_str());
    // a message when the port goes to the HOME menu, to give the system its clocks back (sw::clocks)
    appletSetFocusHandlingMode(AppletFocusHandlingMode_SuspendHomeSleepNotify);
    sw::LoadSettings();
    const sw::Settings& settings = sw::StartSettings();
    // held at start, for this start only: L no sound, R the CPU renderer, ZL OpenGL in place of deko3d (if deko3d's
    // picture is wrong, a way to the debug menu's Renderer), ZR the GPU renderer on the game's own thread
    uint64_t held = HeldAtStart();
    sw::g_no_sound = held & HidNpadButton_L;
    sw::menu::ApplyPicture(settings);
    // deko3d, unless a start on it stopped before its first minute was over (sw::Deko3dCheck): then OpenGL, until
    // deko3d is chosen again in the debug menu
    sw::Renderer renderer = (held & HidNpadButton_R) ? sw::Renderer::Cpu : settings.renderer;
    std::string renderer_note;
    if (renderer == sw::Renderer::Deko3d && (held & HidNpadButton_ZL)) {
        renderer = sw::Renderer::OpenGl;
        renderer_note = "OpenGL for this start (ZL held)";
    }
    if (renderer == sw::Renderer::Deko3d) {
        bool stopped = sw::Deko3dCheckFound();
        if (stopped && !settings.deko3d_failed) {
            sw::CurrentSettings().deko3d_failed = true;
            sw::SaveSettings();
        }
        if (stopped || settings.deko3d_failed) {
            renderer_note = stopped ? "the last start on deko3d stopped before the game had drawn for a minute: OpenGL this time and until deko3d is chosen again"
                                    : "deko3d stopped in its first minute once: OpenGL until deko3d is chosen again in the debug menu";
            renderer = sw::Renderer::OpenGl;
        }
    }
    sw::Init(renderer);

    AppletType at = appletGetAppletType();
    if (at != AppletType_Application && at != AppletType_SystemApplication)
        Fail("Not enough memory in this mode",
             "This was started from the Album, which gives homebrew only a small part of the Switch's memory.\n"
             "The game needs about 1.3 GB.\n\n"
             "Open the Homebrew Menu by holding R while you start any game, then start this again.");

    const std::string title = std::string("Spider-Man 2 (Xbox) for Switch ") + kVersion;
    const std::string footer = "Quit: hold + and - together.  Logs: " + dir + "/logs";
    const std::string start_title = "SPIDER-MAN 2";
    const std::string start_footer = std::string(kVersion) + "     Debug menu: hold ZL + ZR, press -     Quit: hold + and -";
    sw::Loading(start_title, "Looking for the game...", start_footer);
    sw::Pump();

    std::string game = dir + "/game";
    setenv("GAME_DIR", game.c_str(), 1);
    logx::Init((app::ExeDir() / "logs").string(), app::kGame.log);
    sw::StartWatch();
    u64 total = 0, used = 0;
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    u32 hos = hosversionGet();
    LOGI("switch: %s, folder %s, applet type %d, firmware %u.%u.%u, memory %llu MB of %llu MB used", kVersion,
         dir.c_str(), int(at), HOSVER_MAJOR(hos), HOSVER_MINOR(hos), HOSVER_MICRO(hos),
         (unsigned long long)(used >> 20), (unsigned long long)(total >> 20));
    u64 cores = 0;
    svcGetInfo(&cores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    LOGI("switch: started from %s", argc > 0 && argv[0] ? argv[0] : "(no path)");
    LOGI("switch: core mask %llX, sound %s, built for %s SHA-1 %s", (unsigned long long)cores,
         sw::g_no_sound ? "off (L held)" : "on", IMAGE_XBE, kImageSha1);
    if (!renderer_note.empty()) LOGW("switch: %s", renderer_note.c_str());
    // deko3d is checked from here on, the menu before the game too: a start that stops before the game has drawn for
    // a minute (Deko3dCheckFound above) uses OpenGL the next time. Each step of the start goes onto the card at once
    if (sw::UsingDeko3d()) sw::Deko3dCheckStart();
    LOGI("switch: screen %s", sw::ScreenInfo().c_str());
    logx::Sync();
    std::string console_name;
    uint32_t console_menus = 0;
    uint32_t console = ConsoleLanguage(console_name, console_menus);
    sw::text::SetConsole(console_menus ? console_menus : 1);
    sw::menu::SetConsoleLanguage(console ? console : 1);
    sw::launcher::SetConsoleLanguage(console ? console : 1);
    kernel::g_language = sw::CurrentSettings().language ? sw::CurrentSettings().language : console ? console : 1;

    // the player's copy: in game/, or beside the .nro
    std::vector<kernel::EditionPatch> editions;
    for (size_t i = 0; i < kEditionPatchCount; i++)
        if (kEditionPatches[i].size) editions.push_back({kEditionPatches[i].data, kEditionPatches[i].size});
    kernel::GameSearch search = kernel::FindGameCopies({game, dir}, IMAGE_XBE, kImageSha1, kImageCode, editions);
    std::string skipped;
    for (size_t i = 0; i < search.skipped.size() && i < 6; i++) skipped += "\n- " + search.skipped[i];
    if (search.copies.empty())
        Fail("Game not found",
             "Put your own copy of the game in\n  " + game +
                 "\nas one of these:\n"
                 "- a disc image: .iso, .xiso, .cci or .cso, also split for a FAT32\n"
                 "  card (name.1.iso, name.2.iso, ...: put all the parts there)\n"
                 "- the disc's files: default.xbe and the data folder" +
                 (skipped.empty() ? std::string() : "\n\nThese files are there but cannot be used:" + skipped));

    // the pre-launch menu: the mode, the copy and the settings, drawn with the game's own art from the player's copy
    size_t chosen = 0;
    sw::GameMode mode = sw::GameMode::Remaster;
    sw::Canvas loading;  // the menu's first page as the game loads (empty without the game's art)
    {
        std::error_code ec;
        std::filesystem::create_directories("sdmc:/config/SpiderMan2Xbox", ec);
        sm2::achievements::Load("sdmc:/config/SpiderMan2Xbox/achievements.txt");
        sw::art::Art art;
        bool have_art = false;
        for (const kernel::GameCopy& c : search.copies)
            if (c.same_release && (have_art = LoadArt(c, art))) break;
        std::vector<sw::launcher::Copy> copies;
        for (const kernel::GameCopy& c : search.copies)
            copies.push_back({c.name, c.kind, c.regions + (c.edition.empty() ? std::string() : " - " + c.edition),
                              c.same_release});
        sw::launcher::Menu menu(have_art ? &art : nullptr, copies, search.skipped, kVersion);
        LOGI("launcher: %zu copies, %s", copies.size(), have_art ? "drawn with the game's art" : "the plain menu");
        logx::Sync();
        if (!sw::launcher::Run(menu)) {
            LOGI("switch: quit from the pre-launch menu");
            sw::Deko3dCheckQuit();
            logx::Sync();
            sw::clocks::Exit();
            sw::Close();
            std::_Exit(0);
        }
        chosen = std::min(menu.CopyIndex(), search.copies.size() - 1);
        mode = menu.Mode();
        // the controls page on the game's pause screen draws with the game's fonts: kept as the art goes
        if (have_art && mode == sw::GameMode::Remaster) sw::controls_page::Keep(art);
        // a graphics API changed in the menu: the screen drawn with it from now on (held ZL keeps OpenGL otherwise)
        sw::Renderer wanted = sw::CurrentSettings().renderer;
        if (wanted == sw::Renderer::Deko3d && sw::CurrentSettings().deko3d_failed) wanted = sw::Renderer::OpenGl;
        menu.DrawLoading(loading);
        if (loading.w) sw::Picture(loading);
        else sw::Loading(start_title, "Loading...", start_footer);
        // the screen may have left deko3d by itself in the menu (the GPU reported an error): OpenGL in use then
        if (renderer == sw::Renderer::Deko3d && !sw::UsingDeko3d() && sw::UsingGl()) renderer = sw::Renderer::OpenGl;
        if (menu.RendererChanged() && wanted != renderer) {
            sw::Reinit(wanted);
            renderer = wanted;
            LOGI("switch: the pre-launch menu changed the renderer: screen %s", sw::ScreenInfo().c_str());
        }
        sw::Pump();
    }
    sw::StartWithCurrentSettings();
    sw::SetGameMode(mode);
    sm2::SetRemaster(mode == sw::GameMode::Remaster);
    sw::menu::ApplyPicture(sw::Effective(settings));
    if (sw::UsingDeko3d()) sw::Deko3dCheckStart();
    gpu::g_render_thread = sw::UsingGl() && settings.render_thread && !(held & HidNpadButton_ZR);
    LOGI("switch: %s Mode; screen %s, %s", mode == sw::GameMode::Original ? "Original" : "Remaster",
         sw::ScreenInfo().c_str(),
         gpu::g_render_thread ? "render thread"
         : !sw::UsingGl()     ? "no render thread"
         : (held & HidNpadButton_ZR) ? "no render thread (ZR held)"
                                     : "no render thread (settings)");
    // the game's language: the settings', or the console's; Original Mode's voices are the Xbox's choice
    kernel::g_language = settings.language ? settings.language : console ? console : 1;
    sm2::SetVoiceLanguage(sw::Effective(settings).voices);
    LOGI("switch: console language %s, %s", console_name.c_str(), settings.language ? "the game's set in settings.ini" : "the game follows it");
    LOGI("switch: settings: language %u, voices %u, %up, screen %d, upscaling %s, CRT filter %d, anisotropic %ux, rumble %d, buttons %s, clocks CPU %u "
         "GPU %u memory %u MHz (0 stock, 4294 auto), counter %d, volume %u%%, %s renderer, render thread %s, start-up log %s", settings.language, settings.voices,
         settings.resolution, int(settings.screen), settings.sharp ? "sharp" : "smooth", int(settings.crt), settings.anisotropy, int(settings.rumble),
         settings.buttons == sw::Buttons::Switch ? "Switch layout" : "Xbox layout",
         settings.cpu_hz / 1000000, settings.gpu_hz / 1000000, settings.mem_hz / 1000000, int(settings.counter),
         settings.volume,
         settings.renderer == sw::Renderer::Cpu ? "CPU" : settings.renderer == sw::Renderer::OpenGl ? "OpenGL" : "deko3d",
         settings.render_thread ? "on" : "off",
         settings.startup_log ? "on" : "off");

    kernel::GameCopy& copy = search.copies[chosen];
    if (!copy.same_release) {
        char id[16];
        std::snprintf(id, sizeof(id), "%08X", copy.title_id);
        if (!copy.same_entry)
            Fail("Another game or version",
                 copy.name + " holds \"" + copy.title + "\" (title " + id +
                     "),\nnot the release of Spider-Man 2 this build was made from.\n\n"
                     "This build runs only the game whose default.xbe has the SHA-1\n  " +
                     kImageSha1 + "\nThis one's is\n  " + copy.sha1);
        if (!Ask("A different release of the game",
                 copy.name + " holds another release of Spider-Man 2 (" + copy.regions +
                     ")\nthan the one this build was made from: its game code is not the\n"
                     "same, so it will most likely crash. Tell us about it on GitHub.\n\n"
                     "Its default.xbe SHA-1:  " + copy.sha1 + "\nits game code:          " + copy.code +
                     "\nthe build's:            " + kImageCode))
            return 1;
    }
    if (copy.other_edition) {
        if (!copy.edition.empty())
            LOGI("switch: the %s edition of the game (%s), its default.xbe made into the one this build was made from",
                 copy.edition.c_str(), copy.regions.c_str());
        else
            LOGI("switch: another edition of the game (%s), with the game code this build was made from", copy.regions.c_str());
    }
    if (!copy.disc && !fs::is_directory(copy.folder / "data")) {
        std::string g = copy.folder.string();
        bool flat = fs::exists(copy.folder / "game.ini") || fs::is_directory(copy.folder / "packs") ||
                    fs::is_directory(copy.folder / "PACKS");
        Fail("The data folder is missing",
             flat ? "The contents of the data folder are directly in\n\n  " + g +
                        "\n\nMake a folder named data there and move game.ini, movies, packs\nand sound into it, so you "
                        "have:\n\n  " + g + "/default.xbe\n  " + g + "/data/game.ini\n  " + g + "/data/packs/...\n  " + g +
                        "/data/sound/..."
                  : "Copy the data folder from your disc here:\n\n  " + g + "/data\n\n(next to default.xbe, with "
                    "game.ini, movies, packs and sound inside)");
    }
    LOGI("switch: the game from %s (%s)", copy.name.c_str(), copy.kind.c_str());
    if (loading.w) sw::Picture(loading);
    else sw::Loading(start_title, "Loading...", start_footer);
    sw::Pump();

    // the saves in save/, the rest of the Xbox's hard disk in cache/ (hdd/ before 0.1.0, moved there)
    sw::Folders folders = sw::SetUpFolders(app::ExeDir(), copy.title_id);
    // an update that replaced this folder took save/ with it: the copy kept in sdmc:/config puts it back
    if (sw::RestoreSaves(folders)) {
        sw::Loading(start_title, "Your saves were put back from their copy. Loading...", start_footer);
        sw::Pump();
    }
    kernel::UseSaveFolders(copy.title_id, folders.saves.string(), folders.title_data.string());

    // the key a release's locked .nro opens with, for the debug menu's Update
    sw::update::SetGame(copy.xbe, copy.same_release);
    if (copy.disc) kernel::MountDisc(std::move(copy.disc));
    if (app::kGame.init) app::kGame.init();
    // the achievements (read for the pre-launch menu, outside the port's folder as the saves' copy is, so an update
    // or another folder keeps them) and the HUD's setting: Remaster Mode's
    if (mode == sw::GameMode::Remaster) sw::notices::Start();
    if (!kernel::Boot(std::move(copy.xbe), IMAGE_XBE, copy.folder.string(), folders.cache.string()))
        Fail("The game did not start", "See the newest file in " + dir + "/logs");
    sw::StartSaveBackup(folders);

    // the guest runs on its own threads. This one keeps the applet alive, runs the debug menu and puts things on
    // screen: until the game draws its first picture, "Loading...", or with the start-up log on, the newest log
    // lines, so a photo says how far it got. It takes no lock a game thread could hold for long, so quitting works
    // even when the game hangs.
    uint64_t last_text = 0;
    kernel::NameHostThread("main");  // the menu and the applet, off the game's core (it is above the game's priority)
    while (appletMainLoop() && !sw::QuitRequested() && !sw::update::RestartRequested()) {
        svcSleepThread(16'000'000);
        sw::menu::Update();
        sw::notices::Update();
        sw::controls_page::Update();
        uint64_t now = armTicksToNs(armGetSystemTick());
        if (settings.startup_log && !sw::ShowingGame() && now - last_text > 250'000'000ull) {
            std::string recent;
            if (logx::Recent(22, recent)) {
                std::string cut;  // one screen line each
                size_t start = 0;
                while (start < recent.size()) {
                    size_t end = recent.find('\n', start);
                    if (end == std::string::npos) end = recent.size();
                    cut += recent.substr(start, std::min<size_t>(end - start, 76)) + "\n";
                    start = end + 1;
                }
                sw::Message(title, cut, footer);
                last_text = now;
            }
        }
        sw::Pump();
    }
    LOGI("switch: quitting");
    sw::Deko3dCheckQuit();
    sw::rumble::Stop();
    // what the game was still writing onto the card, then the saves' copy brought up to date
    kernel::FlushOpenFiles();
    sw::BackUpSavesNow();
    sw::clocks::Exit();
    logx::Sync();  // the lines not on the card yet (the watch thread puts them there every 250 ms)
    sw::Close();
    sw::update::StartNext();  // after an update: the new .nro, through the Homebrew loader
    std::_Exit(0);
}
