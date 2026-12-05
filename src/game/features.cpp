// The port's own features over the game: the HUD shown or hidden, photo mode, achievements. The pad hook
// (app::GameInfo::pad) runs every time the game reads its controller, on its own thread; the game's render
// (0x0026E050, once a frame on the same thread) does what needs the game's code called, and the camera.
//
// The HUD: the game's debug options (the object at [0x00501450], a byte a flag from +4) have one the retail game still
// reads before it draws its interface (the HUD at 0x001DCC90, called from the render, and the messages' box from
// 0x0026ADC0): flag 0x32. Set, the game draws neither; its menus and the pause screen are drawn apart from it.
//
// Photo mode: the game's own pause (0x0026ACA0 on the game object [0x00500E90], what its pause screen calls; undone
// by 0x0025F300) stops the world, without the pause screen, which is only pushed by the frontend. The camera: the
// current camera object ([0x004F9B14]) keeps its matrices in a block at +4: world to view at +0x40 and +0x140, view
// to world at +0x80 (rows right, up, forward, position; y up), the projection at +0xC0. Its setter 0x00253D80
// (slot, matrix), slot 1 the view, slot 3 the projection, fills the copies; the render then works the culling planes
// out from +0x80 (0x0026BF20, 0x002617D0), so a view put in through the setter moves everything together. Photo mode
// sets its own view each frame through it and swaps its own in when the game sets one. The zoom narrows the field
// of view the render hands the renderer (nglSetPerspective 0x00343E30, degrees, from camera::compute 0x0026BF20),
// never wider than the game's: the culling planes are worked out from the game's.
#include "game/features.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "game/achievements.h"
#include "game/button_icons.h"
#include "game/hud_style.h"
#include "game/states.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

#if defined(__SWITCH__) || defined(XBE_GL_HARNESS)
#include "gl/gl_backend.h"
#define SM2_PHOTO_FILTERS 1
#endif

namespace sm2 {

namespace {

constexpr uint32_t kOptions = 0x00501450;      // the debug options object
constexpr uint32_t kNoInterface = 0x32;        // its flag: no HUD, no messages' box
constexpr uint32_t kGameObj = 0x00500E90;      // the game
constexpr uint32_t kFrontend = 0x004F6AE0;     // the frontend's screens: +0x18 the one shown, below 0 none
constexpr uint32_t kGamePause = 0x0026ACA0;    // game::pause (thiscall)
constexpr uint32_t kGameUnpause = 0x0025F300;  // game::unpause(bool) (thiscall)
constexpr uint32_t kPaused = 0x1F2;            // the game's: paused
constexpr uint32_t kInterfaceOn = 0x1EE;       // the game's: its interface is up (a level is running)
constexpr uint32_t kCutscene = 0x004F8334;     // set while the game shows no interface of its own (cutscenes)
constexpr uint32_t kCurCamera = 0x004F9B14;    // the camera drawn from
constexpr uint32_t kSetMatrix = 0x00253D80;    // camera::set_matrix(slot, matrix) (thiscall)

// photo mode's camera: how fast, how far from where it started
constexpr float kMoveSpeed = 4.0f;   // units (about metres) a second
constexpr float kTurnSpeed = 1.6f;   // radians a second
constexpr float kMaxDistance = 20.0f;
constexpr float kMaxZoom = 4.0f;

constexpr uint16_t kBack = 32, kL3 = 64, kR3 = 128, kStart = 16;
constexpr uint16_t kUp = 1, kDown = 2, kLeft = 4, kRight = 8;

uint64_t NowMs() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
}

bool Readable(uint32_t va) { return va && mem::IsCommitted(va); }
uint8_t R8(uint32_t va) { return *static_cast<uint8_t*>(kernel::HostPtr(va)); }
void W8(uint32_t va, uint8_t v) { *static_cast<uint8_t*>(kernel::HostPtr(va)) = v; }

std::atomic<bool> g_remaster{true};
#if !defined(__SWITCH__)
// the test builds: XBE_MODE=original plays in Original Mode
[[maybe_unused]] const bool g_env_mode = [] {
    const char* m = std::getenv("XBE_MODE");
    if (m && std::strcmp(m, "original") == 0) g_remaster = false;
    return true;
}();
#endif
// the Remaster functions here (SetFunctions)
std::atomic<bool> g_photo_ok{true}, g_hud_ok{true}, g_achievements_ok{true}, g_controls_ok{true};
// the pause screen up, the controls page open (the pad's, for the screen's drawing)
std::atomic<bool> g_pause_up{false}, g_controls{false};
std::atomic<bool> g_hud_hidden{false};
std::atomic<bool> g_photo{false};
std::atomic<int> g_filter{0};
std::atomic<bool> g_help{true};
std::atomic<float> g_zoom{1.0f};
std::atomic<int> g_request{0};  // photo mode: 1 open, -1 close (pad, for the render hook)
std::mutex g_events_lock;
std::vector<Event> g_events;

void Post(Event e) {
    std::lock_guard<std::mutex> lock(g_events_lock);
    if (g_events.size() < 32) g_events.push_back(e);
}

// the pad's state between polls
uint16_t g_prev = 0;
bool g_back_down = false, g_back_used = false;
uint64_t g_back_pulse_until = 0;
bool g_was_photo = false, g_block = false;  // after photo mode: nothing for the game until every button is let go

// photo mode's camera input, from the pad: sticks -1..1, up/down, zoom in/out 0..1
struct CamInput {
    float lx = 0, ly = 0, rx = 0, ry = 0, up = 0, down = 0, zin = 0, zout = 0;
    bool reset = false;
} g_in;

// the camera itself (game thread only)
struct Camera {
    float start[3] = {}, pos[3] = {};
    float yaw = 0, pitch = 0, yaw0 = 0, pitch0 = 0;
    float saved_view[16] = {};  // the game's, put back on leaving
    uint32_t buf = 0;           // guest memory for the matrices handed to the game (16-byte aligned: movaps)
    float view[16] = {};
    std::chrono::steady_clock::time_point last{};
} g_cam;

// world to view from the camera's position and angles (D3D rows: v' = v * M; right = up x forward, y up)
void BuildView() {
    float cp = std::cos(g_cam.pitch), sp = std::sin(g_cam.pitch);
    float f[3] = {cp * std::sin(g_cam.yaw), sp, cp * std::cos(g_cam.yaw)};
    float r[3] = {f[2], 0.0f, -f[0]};
    float rl = std::sqrt(r[0] * r[0] + r[2] * r[2]);
    if (rl < 1e-6f) r[0] = 1, r[2] = 0, rl = 1;
    r[0] /= rl, r[2] /= rl;
    float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
    const float* p = g_cam.pos;
    float* v = g_cam.view;
    for (int i = 0; i < 3; i++) {
        v[i * 4 + 0] = r[i];
        v[i * 4 + 1] = u[i];
        v[i * 4 + 2] = f[i];
        v[i * 4 + 3] = 0;
    }
    v[12] = -(p[0] * r[0] + p[1] * r[1] + p[2] * r[2]);
    v[13] = -(p[0] * u[0] + p[1] * u[1] + p[2] * u[2]);
    v[14] = -(p[0] * f[0] + p[1] * f[1] + p[2] * f[2]);
    v[15] = 1;
}

float Stick(int16_t v) {
    float f = float(v) / 32767.0f;
    const float dead = 0.18f;
    if (std::fabs(f) < dead) return 0;
    return (f > 0 ? f - dead : f + dead) / (1 - dead);
}

// the game's interface flag, as the player wants it (photo mode hides it too)
void ApplyInterface() {
    uint32_t opts = Readable(kOptions) ? kernel::R32(kOptions) : 0;
    if (!Readable(opts)) return;
    uint8_t want = (g_hud_hidden.load(std::memory_order_relaxed) || g_photo.load(std::memory_order_relaxed)) ? 1 : 0;
    if (R8(opts + 4 + kNoInterface) != want) W8(opts + 4 + kNoInterface, want);
}

#if !defined(__SWITCH__)
// test builds: a file "dump" in the run folder writes the guest's first 64 MB and physical memory at 0x80000000 (64
// MB; pages not committed as zeros) to dump_<n>.bin and is removed, for comparing the game's memory between two moments
void DebugDump() {
    static int n = 0;
    FILE* f = std::fopen("dump", "rb");
    if (!f) return;
    std::fclose(f);
    std::remove("dump");
    char name[32];
    std::snprintf(name, sizeof name, "dump_%d.bin", n++);
    FILE* out = std::fopen(name, "wb");
    if (!out) return;
    static uint8_t zero[4096];
    for (uint32_t va = 0; va < (64u << 20); va += 4096)
        std::fwrite(mem::IsCommitted(va) ? kernel::HostPtr(va) : zero, 1, 4096, out);
    for (uint32_t va = 0x80000000u; va < 0x84000000u; va += 4096)
        std::fwrite(mem::IsCommitted(va) ? kernel::HostPtr(va) : zero, 1, 4096, out);
    std::fclose(out);
    LOGI("features: guest memory written to %s", name);
}

// the Remaster functions turned off as the settings do: XBE_REMASTER_OFF at start, or a file "functions" holding the
// number (1 photo mode, 2 the HUD button, 4 achievements, 8 the controls page, added up), read and removed
void SetFunctionsOff(int off) {
    SetFunctions(!(off & 1), !(off & 2), !(off & 4));
    SetControlsPage(!(off & 8));
}
void DebugFunctions() {
    static bool started = false;
    if (!started) {
        started = true;
        if (const char* e = std::getenv("XBE_REMASTER_OFF")) SetFunctionsOff(std::atoi(e));
    }
    FILE* f = std::fopen("functions", "rb");
    if (!f) return;
    int off = 0;
    if (std::fscanf(f, "%d", &off) != 1) off = 0;
    std::fclose(f);
    std::remove("functions");
    SetFunctionsOff(off);
}

// a file "gvars": every game variable (the scripts' gv_ table: both lists) with its value, into gvars_<n>.txt
void DebugGameVars() {
    static int n = 0;
    FILE* f = std::fopen("gvars", "rb");
    if (!f) return;
    std::fclose(f);
    std::remove("gvars");
    char name[32];
    std::snprintf(name, sizeof name, "gvars_%d.txt", n++);
    FILE* out = std::fopen(name, "w");
    if (!out) return;
    for (uint32_t list : {0x4FE5B8u, 0x4FE5BCu}) {
        uint32_t table = kernel::R32(list);
        if (!table) continue;
        uint32_t entries = kernel::R32(table + 0x0C), count = kernel::R32(table + 0x10);
        std::fprintf(out, "# list %08X: %u entries\n", list, count);
        for (uint32_t i = 0; i < count && i < 100000; i++) {
            uint32_t s = kernel::R32(entries + i * 8), v = kernel::R32(entries + i * 8 + 4);
            float value = 0;
            if (v) std::memcpy(&value, kernel::HostPtr(v), 4);
            std::fprintf(out, "%s = %g (at %08X)\n", s ? static_cast<const char*>(kernel::HostPtr(s)) : "?", value, v);
        }
    }
    std::fclose(out);
    LOGI("features: game variables written to %s", name);
}
#endif

// photo mode's pad: the camera's controls, the game sees nothing
void PhotoPad(input::Pad& pad, uint16_t pressed) {
    g_in.lx = Stick(pad.lx);
    g_in.ly = Stick(pad.ly);
    g_in.rx = Stick(pad.rx);
    g_in.ry = Stick(pad.ry);
    g_in.down = pad.analog[6] / 255.0f;  // ZL
    g_in.up = pad.analog[7] / 255.0f;    // ZR
    g_in.zout = pad.analog[5] / 255.0f;  // L (the Xbox's white)
    g_in.zin = pad.analog[4] / 255.0f;   // R (black)
    if (pressed & kR3) g_in.reset = true;
    if (pressed & (kLeft | kRight)) {
        int f = g_filter.load();
        f = (f + (pressed & kRight ? 1 : kPhotoFilters - 1)) % kPhotoFilters;
        g_filter = f;
        if (f && g_achievements_ok.load()) achievements::PhotoUsed(f);
    }
    if (pressed & kUp) g_help = !g_help.load();
    if (pressed & kStart) g_request = -1;
    input::Pad none;
    none.connected = pad.connected;
    pad = none;
}

// ---- photo mode, from the game's render (its thread, a context to call the game with) ----

bool CanPause() {
    if (!Readable(kGameObj)) return false;
    uint32_t game = kernel::R32(kGameObj);
    if (!Readable(game)) return false;
    if (R8(game + kPaused) || !R8(game + kInterfaceOn) || R8(kCutscene)) return false;
    uint32_t fe = kernel::R32(kFrontend);
    if (Readable(fe) && int32_t(kernel::R32(fe + 0x18)) >= 0) return false;  // a frontend screen is up
    return true;
}

}  // namespace

bool InPlay() { return CanPause() && !g_photo.load(); }

namespace {
// the game's pause screen: the level paused (its interface up) under a frontend screen, not photo mode's pause
bool PauseScreen() {
    if (g_photo.load() || !Readable(kGameObj)) return false;
    uint32_t game = kernel::R32(kGameObj);
    if (!Readable(game) || !R8(game + kPaused) || !R8(game + kInterfaceOn)) return false;
    uint32_t fe = kernel::R32(kFrontend);
    return Readable(fe) && int32_t(kernel::R32(fe + 0x18)) >= 0;
}
}  // namespace

void SetControlsPage(bool on) {
    if (g_controls_ok.exchange(on) != on) LOGI("features: the controls page %s", on ? "on" : "off");
}
bool ControlsPageOn() { return g_controls_ok.load(std::memory_order_relaxed); }
bool PauseScreenUp() { return g_pause_up.load(std::memory_order_relaxed); }
bool ControlsPageShown() { return g_controls.load(std::memory_order_relaxed); }

namespace {

void CallThis(X86Context& ctx, uint32_t fn, uint32_t self, std::initializer_list<uint32_t> args) {
    X86Context saved = ctx;
    ctx.ecx = self;
    kernel::CallGuest(ctx, fn, args);
    ctx = saved;
}

void Enter(X86Context& ctx) {
    if (!CanPause()) {
        LOGI("features: photo mode refused: the game can't pause here");
        Post(Event::PhotoRefused);
        return;
    }
    uint32_t game = kernel::R32(kGameObj);
    CallThis(ctx, kGamePause, game, {});
    if (!R8(game + kPaused)) {
        LOGI("features: photo mode refused: the game did not pause");
        Post(Event::PhotoRefused);
        return;
    }
    // the camera as the game left it: view to world's rows are right, up, forward, position
    uint32_t cam = kernel::R32(kCurCamera);
    uint32_t block = Readable(cam) ? kernel::R32(cam + 4) : 0;
    if (!Readable(block)) {
        CallThis(ctx, kGameUnpause, game, {0});
        LOGI("features: photo mode refused: no camera");
        Post(Event::PhotoRefused);
        return;
    }
    if (!g_cam.buf) g_cam.buf = mem::AllocSystem(128, 16);
    float c[16];
    std::memcpy(c, kernel::HostPtr(block + 0x80), 64);
    std::memcpy(g_cam.saved_view, kernel::HostPtr(block + 0x40), 64);
    for (int i = 0; i < 3; i++) g_cam.start[i] = g_cam.pos[i] = c[12 + i];
    g_cam.yaw = g_cam.yaw0 = std::atan2(c[8], c[10]);
    g_cam.pitch = g_cam.pitch0 = std::asin(std::clamp(c[9], -1.0f, 1.0f));
    g_cam.last = std::chrono::steady_clock::now();
    BuildView();
    g_in = {};
    g_zoom = 1.0f;
    g_photo = true;
    ApplyInterface();
    if (g_achievements_ok.load()) achievements::PhotoUsed(0);
    LOGI("features: photo mode on");
    Post(Event::PhotoOn);
}

void Leave(X86Context& ctx, bool unpause) {
    g_photo = false;
    g_filter = 0;
    g_zoom = 1.0f;
    ApplyInterface();
    // the game's camera back as it was
    uint32_t cam = kernel::R32(kCurCamera);
    if (g_cam.buf && Readable(cam) && Readable(kernel::R32(cam + 4))) {
        std::memcpy(kernel::HostPtr(g_cam.buf), g_cam.saved_view, 64);
        CallThis(ctx, kSetMatrix, cam, {1, g_cam.buf});
    }
    if (unpause && Readable(kGameObj)) {
        uint32_t game = kernel::R32(kGameObj);
        if (Readable(game) && R8(game + kPaused)) CallThis(ctx, kGameUnpause, game, {0});
    }
    LOGI("features: photo mode off");
    Post(Event::PhotoOff);
}

// the pad's input over the time since the last frame; the view handed to the camera
void MoveCamera(X86Context& ctx) {
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - g_cam.last).count();
    g_cam.last = now;
    dt = std::clamp(dt, 0.0f, 0.1f);
    if (g_in.reset) {
        g_in.reset = false;
        for (int i = 0; i < 3; i++) g_cam.pos[i] = g_cam.start[i];
        g_cam.yaw = g_cam.yaw0;
        g_cam.pitch = g_cam.pitch0;
        g_zoom = 1.0f;
    }
    float zoom = g_zoom.load();
    // turning slows as the zoom narrows the view
    g_cam.yaw += g_in.rx * kTurnSpeed * dt / zoom;
    g_cam.pitch = std::clamp(g_cam.pitch + g_in.ry * kTurnSpeed * dt / zoom, -1.48f, 1.48f);
    float cp = std::cos(g_cam.pitch);
    float f[3] = {cp * std::sin(g_cam.yaw), std::sin(g_cam.pitch), cp * std::cos(g_cam.yaw)};
    float r[3] = {std::cos(g_cam.yaw), 0.0f, -std::sin(g_cam.yaw)};
    float step = kMoveSpeed * dt;
    float move[3];
    for (int i = 0; i < 3; i++) move[i] = (f[i] * g_in.ly + r[i] * g_in.lx) * step;
    move[1] += (g_in.up - g_in.down) * step;
    float next[3], d2 = 0;
    for (int i = 0; i < 3; i++) {
        next[i] = g_cam.pos[i] + move[i];
        d2 += (next[i] - g_cam.start[i]) * (next[i] - g_cam.start[i]);
    }
    // kept near where it started: the game streams and draws the city around its own camera
    if (d2 > kMaxDistance * kMaxDistance) {
        float k = kMaxDistance / std::sqrt(d2);
        for (int i = 0; i < 3; i++) next[i] = g_cam.start[i] + (next[i] - g_cam.start[i]) * k;
    }
    for (int i = 0; i < 3; i++) g_cam.pos[i] = next[i];
    zoom *= std::pow(2.0f, (g_in.zin - g_in.zout) * dt);
    g_zoom = std::clamp(zoom, 1.0f, kMaxZoom);
    BuildView();
    uint32_t cam = kernel::R32(kCurCamera);
    if (!g_cam.buf || !Readable(cam) || !Readable(kernel::R32(cam + 4))) return;
    std::memcpy(kernel::HostPtr(g_cam.buf), g_cam.view, 64);
    CallThis(ctx, kSetMatrix, cam, {1, g_cam.buf});
}

void PhotoFrame(X86Context& ctx) {
    int req = g_request.exchange(0);
    bool on = g_photo.load();
    if (req == 1 && !on) Enter(ctx);
    else if (req == -1 && on) Leave(ctx, true);
    else if (on) {
        // something else let the game go (a load, the game's own pause screen): photo mode ends with it
        uint32_t game = Readable(kGameObj) ? kernel::R32(kGameObj) : 0;
        if (!Readable(game) || !R8(game + kPaused)) Leave(ctx, false);
        else MoveCamera(ctx);
    }
#if defined(SM2_PHOTO_FILTERS)
    glr::g_photo_filter.store(uint8_t(g_photo.load() ? g_filter.load() : 0), std::memory_order_relaxed);
#endif
}

}  // namespace

void Pad(int port, input::Pad& pad) {
    // in both modes: the button icons as the Switch's buttons (the controls are the Switch's in both)
    if (port == 0) button_icons::Tick();
    // Original Mode: the game gets the pad as it is pressed, and nothing else of the port's runs
    if (port != 0 || !g_remaster.load(std::memory_order_relaxed)) return;
#if !defined(__SWITCH__)
    DebugDump();
    DebugGameVars();
    DebugFunctions();
#endif
    if (g_achievements_ok.load(std::memory_order_relaxed)) achievements::Tick();
    hud_style::Tick();  // the HUD's style (the settings'): its texture found and redrawn
    const uint64_t now = NowMs();
    const uint16_t b = pad.buttons, pressed = b & ~g_prev;
    g_prev = b;

    // the controls page, on the game's pause screen: - opens it; -, + or the game's B close it. Nothing reaches the
    // game while it is open, nor after it until every button is let go
    const bool pause_up = g_controls_ok.load(std::memory_order_relaxed) && PauseScreen();
    if (pause_up != g_pause_up.load()) {
        g_pause_up = pause_up;
        LOGI("features: the pause screen %s", pause_up ? "up" : "down");
    }
    static bool b_was = false;
    const bool b_now = pad.analog[1] > 30, b_pressed = b_now && !b_was;
    b_was = b_now;
    if (g_controls.load()) {
        if (!pause_up || (pressed & (kBack | kStart)) || b_pressed) {
            g_controls = false;
            g_block = true;
            // a - that closed it, still held: not a press for the game when let go
            g_back_down = (b & kBack) != 0;
            g_back_used = true;
            LOGI("features: the controls page closed");
        }
        input::Pad none;
        none.connected = pad.connected;
        pad = none;
        return;
    }
    if (pause_up && (pressed & kBack)) {
        g_controls = true;
        g_back_down = false;
        LOGI("features: the controls page opened");
        input::Pad none;
        none.connected = pad.connected;
        pad = none;
        return;
    }

    // - held: R3 hides or shows the HUD, L3 opens or closes photo mode. A - pressed alone reaches the game when it
    // is let go (a short press), as the game gets nothing of - while it is held. With both turned off, - is the
    // game's as in Original Mode
    const bool photo_ok = g_photo_ok.load(std::memory_order_relaxed), hud_ok = g_hud_ok.load(std::memory_order_relaxed);
    if (!photo_ok && !hud_ok) {
        g_back_down = false;
    } else if (b & kBack) {
        if (!g_back_down) g_back_down = true, g_back_used = false;
        if ((pressed & kR3) && hud_ok) {
            bool hide = !g_hud_hidden.load();
            g_hud_hidden = hide;
            g_back_used = true;
            LOGI("features: HUD %s", hide ? "hidden" : "shown");
            Post(hide ? Event::HudHidden : Event::HudShown);
        }
        if (pressed & kL3) {
            if (photo_ok || g_photo.load()) g_request = g_photo.load() ? -1 : 1;
            else {
                LOGI("features: photo mode is turned off");
                Post(Event::PhotoTurnedOff);
            }
            g_back_used = true;
        }
        pad.buttons &= uint16_t(~(kBack | kL3 | kR3));
    } else if (g_back_down) {
        g_back_down = false;
        if (!g_back_used) g_back_pulse_until = now + 150;
    }
    ApplyInterface();
    bool photo = g_photo.load();
    if (g_was_photo && !photo) g_block = true;  // + that closed it is still held: not a pause for the game
    g_was_photo = photo;
    if (photo) {
        PhotoPad(pad, pressed);
        return;
    }
    if (g_block) {
        bool any = pad.buttons || std::abs(pad.lx) > 8000 || std::abs(pad.ly) > 8000 || std::abs(pad.rx) > 8000 ||
                   std::abs(pad.ry) > 8000;
        for (uint8_t a : pad.analog) any |= a > 30;
        if (any) {
            input::Pad none;
            none.connected = pad.connected;
            pad = none;
            return;
        }
        g_block = false;
    }
    if (now < g_back_pulse_until) pad.buttons |= kBack;
}

std::vector<Event> TakeEvents() {
    std::lock_guard<std::mutex> lock(g_events_lock);
    std::vector<Event> out;
    out.swap(g_events);
    return out;
}

void SetRemaster(bool on) {
    g_remaster = on;
    if (!on) g_hud_hidden = false;
}
void SetFunctions(bool photo_mode, bool hud_button, bool achievements) {
    const bool changed = (g_photo_ok.exchange(photo_mode) != photo_mode) | (g_hud_ok.exchange(hud_button) != hud_button) |
                         (g_achievements_ok.exchange(achievements) != achievements);
    if (changed)
        LOGI("features: photo mode %s, the HUD button %s, achievements %s", photo_mode ? "on" : "off", hud_button ? "on" : "off",
             achievements ? "on" : "off");
    if (!hud_button) g_hud_hidden = false;
    // turned off while open: it closes (on the game's thread, as - and L3 would)
    if (!photo_mode && g_photo.load()) g_request = -1;
}
bool Remaster() { return g_remaster.load(std::memory_order_relaxed); }
bool HudHidden() { return g_hud_hidden.load(); }
void SetHudHidden(bool hidden) { g_hud_hidden = hidden && g_remaster.load() && g_hud_ok.load(); }
bool PhotoOn() { return g_photo.load(); }
int PhotoFilter() { return g_photo.load() ? g_filter.load() : 0; }
bool PhotoHelp() { return g_help.load(); }
float PhotoZoom() { return g_zoom.load(); }

const char* PhotoFilterName(int filter, int lang) {
    static const char* const kNames[2][kPhotoFilters] = {
        {"No filter", "Black and white", "Sepia", "Comic", "Vintage", "Noir", "Vivid"},
        {"Sin filtro", "Blanco y negro", "Sepia", "Cómic", "Vintage", "Noir", "Vívido"},
    };
    if (filter < 0 || filter >= kPhotoFilters) filter = 0;
    return kNames[lang == 1 ? 1 : 0][filter];
}

}  // namespace sm2

// nglSetPerspective(fov in degrees, near, far), from camera::compute's call (returning to 0x0026C1B8): in photo mode
// the field of view narrowed by the zoom
X86_EXTERN_FUNC(__imp__sub_00343E30);
X86_FUNC(sub_00343E30) {
    using namespace sm2;
    if (g_photo.load(std::memory_order_relaxed) && kernel::R32(ctx.esp) == 0x0026C1B8u) {
        float zoom = g_zoom.load(std::memory_order_relaxed), fov;
        std::memcpy(&fov, kernel::HostPtr(ctx.esp + 4), 4);
        if (zoom > 1.0f && fov > 1.0f && fov < 179.0f) {
            const float k = 3.14159265f / 360.0f;
            fov = std::atan(std::tan(fov * k) / zoom) / k;
            std::memcpy(kernel::HostPtr(ctx.esp + 4), &fov, 4);
        }
    }
    __imp__sub_00343E30(ctx, base);
}

// camera::set_matrix(slot, matrix): in photo mode the current camera gets photo mode's view (slot 1) and its
// projection narrowed by the zoom (slot 3), whoever sets them
X86_EXTERN_FUNC(__imp__sub_00253D80);
X86_FUNC(sub_00253D80) {
    using namespace sm2;
    if (g_photo.load(std::memory_order_relaxed) && g_cam.buf && ctx.ecx == kernel::R32(kCurCamera)) {
        uint32_t slot = kernel::R32(ctx.esp + 4), m = kernel::R32(ctx.esp + 8);
        if (slot == 1 && m != g_cam.buf) {
            std::memcpy(kernel::HostPtr(g_cam.buf), g_cam.view, 64);
            kernel::W32(ctx.esp + 8, g_cam.buf);
        } else if (slot == 3 && Readable(m)) {
            float zoom = g_zoom.load(std::memory_order_relaxed);
            if (zoom > 1.0f) {
                float p[16];
                std::memcpy(p, kernel::HostPtr(m), 64);
                p[0] *= zoom;
                p[5] *= zoom;
                std::memcpy(kernel::HostPtr(g_cam.buf + 64), p, 64);
                kernel::W32(ctx.esp + 8, g_cam.buf + 64);
            }
        }
    }
    __imp__sub_00253D80(ctx, base);
}

// the game's render, once a frame: photo mode's pause and camera first
X86_EXTERN_FUNC(__imp__sub_0026E050);
X86_FUNC(sub_0026E050) {
    sm2::states::Frame();  // the debug menu's save states, in both modes
    sm2::PhotoFrame(ctx);
    __imp__sub_0026E050(ctx, base);
}
