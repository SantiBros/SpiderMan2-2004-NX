#include "switch/screen.h"

#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <vector>

#include "core/log.h"
#include "gl/dk_gl.h"
#include "gl/gl_api.h"
#include "gl/gl_backend.h"
#include "switch/state.h"

namespace sw {

namespace {

constexpr uint32_t kWidth = 1280, kHeight = 720;
constexpr uint32_t kBack = 0xFF301A10;   // dark blue, ABGR
constexpr uint32_t kText = 0xFFFFFFFF;
constexpr uint32_t kTitle = 0xFF40C8FF;  // amber
constexpr uint32_t kGray = 0xFFA8A8A8;

enum class Mode { None, Framebuffer, Gl };
std::atomic<Mode> g_mode{Mode::None};
std::string g_info = "none";

// framebuffer mode
Framebuffer g_fb;

// GL mode: through deko3d (gl/dk_gl.cpp, g_dk) or EGL and Mesa
bool g_dk = false;
EGLDisplay g_dpy = EGL_NO_DISPLAY;
EGLSurface g_surface = EGL_NO_SURFACE;
EGLContext g_ctx = EGL_NO_CONTEXT;
bool g_main_gl = false;                // the main thread holds the context
std::atomic<bool> g_gl_wanted{false};  // the renderer asked for it
std::atomic<bool> g_gl_released{false};
std::vector<uint32_t> g_canvas;        // the text screen, drawn on the CPU and shown as an image

std::mutex g_lock;  // guards what is waiting for the next Pump, never held while presenting
std::string g_title, g_detail, g_footer;
bool g_text_dirty = false;
std::vector<uint32_t> g_picture;  // a whole screen in place of the text (the pre-launch menu), under g_lock
std::vector<uint32_t> g_frame;  // the newest game frame
uint32_t g_frame_w = 0, g_frame_h = 0;
bool g_frame_dirty = false;
std::atomic<bool> g_game{false};

// libnx's console font: 256 glyphs of 16x16, each 16 rows of 16 bits with the leftmost pixel in the top bit. Code
// page 437 lacks letters the port's menus need in Portuguese, French and Italian (ã, õ, the capitals with accents):
// they are made from the plain letters and put in place of control characters' glyphs (Cp437() below)
struct Extra {
    uint8_t slot, base;
    bool capital;
    uint16_t accent[2];  // the accent's rows, as the font's: two pixels a bit
};
constexpr uint16_t kTilde[2] = {0x03CF, 0x0F3C}, kTildeCap[2] = {0x0F3C, 0x3CF0};
constexpr uint16_t kAcute[2] = {0x00F0, 0x03C0}, kGrave[2] = {0x0F00, 0x03C0}, kCirc[2] = {0x03C0, 0x0C30};
constexpr Extra kExtras[] = {
    {0x02, 'a', false, {kTilde[0], kTilde[1]}},   {0x03, 'o', false, {kTilde[0], kTilde[1]}},
    {0x04, 'A', true, {kTildeCap[0], kTildeCap[1]}}, {0x05, 'O', true, {kTildeCap[0], kTildeCap[1]}},
    {0x06, 'A', true, {kCirc[0], kCirc[1]}},      {0x07, 'E', true, {kCirc[0], kCirc[1]}},
    {0x08, 'O', true, {kCirc[0], kCirc[1]}},      {0x0B, 'A', true, {kAcute[0], kAcute[1]}},
    {0x0C, 'I', true, {kAcute[0], kAcute[1]}},    {0x0E, 'O', true, {kAcute[0], kAcute[1]}},
    {0x0F, 'U', true, {kAcute[0], kAcute[1]}},    {0x10, 'A', true, {kGrave[0], kGrave[1]}},
    {0x11, 'E', true, {kGrave[0], kGrave[1]}},    {0x12, 'I', true, {kGrave[0], kGrave[1]}},
    {0x13, 'O', true, {kGrave[0], kGrave[1]}},    {0x14, 'U', true, {kGrave[0], kGrave[1]}},
    {0x15, 'I', true, {kCirc[0], kCirc[1]}},      {0x16, 'U', true, {kCirc[0], kCirc[1]}},
};
const uint16_t* Font() {
    static uint16_t font[256 * 16];
    static bool made = false;
    if (!made) {
        std::copy_n(static_cast<const uint16_t*>(consoleGetDefault()->font.gfx), 256 * 16, font);
        for (const Extra& e : kExtras) {
            uint16_t* g = font + 16 * e.slot;
            const uint16_t* b = font + 16 * e.base;
            // a capital moves down two rows (the font's last two are empty) for its accent above it
            for (int r = 0; r < 16; r++) g[r] = e.capital ? (r >= 2 ? b[r - 2] : 0) : b[r];
            if (e.capital) {
                g[0] |= e.accent[0];
                g[1] |= e.accent[1];
            } else {
                g[0] |= e.accent[0], g[1] |= e.accent[0];
                g[2] |= e.accent[1], g[3] |= e.accent[1];
            }
        }
        made = true;
    }
    return font;
}

void Glyph(uint32_t* dst, uint32_t stride, int x, int y, uint8_t c, uint32_t color, uint32_t w = kWidth,
           uint32_t h = kHeight, int scale = 1) {
    if (x < 0 || y < 0 || x + 16 * scale > int(w) || y + 16 * scale > int(h)) return;
    const uint16_t* g = Font() + 16 * c;
    for (int r = 0; r < 16 * scale; r++)
        for (int i = 0; i < 16 * scale; i++)
            if (g[r / scale] & (0x8000 >> (i / scale))) dst[size_t(y + r) * stride + x + i] = color;
}

// the overlays: what the main thread set (under g_lock), and each drawer's copy
struct Layer {
    std::vector<uint32_t> px;
    uint32_t w = 0, h = 0;
    int x = 0, y = 0;
    uint64_t version = 0;
};
Layer g_layers[kLayers];

// a's pixels over dst by their alpha (framebuffer mode)
void Blend(uint32_t* dst, uint32_t stride, const Layer& l) {
    for (uint32_t r = 0; r < l.h; r++) {
        int y = l.y + int(r);
        if (y < 0 || y >= int(kHeight)) continue;
        for (uint32_t c = 0; c < l.w; c++) {
            int x = l.x + int(c);
            if (x < 0 || x >= int(kWidth)) continue;
            uint32_t s = l.px[size_t(r) * l.w + c], a = s >> 24;
            if (!a) continue;
            uint32_t& d = dst[size_t(y) * stride + x];
            if (a == 255) {
                d = s | 0xFF000000u;
                continue;
            }
            uint32_t out = 0xFF000000u;
            for (int k = 0; k < 24; k += 8) {
                uint32_t sv = (s >> k) & 255, dv = (d >> k) & 255;
                out |= ((sv * a + dv * (255 - a) + 127) / 255) << k;
            }
            d = out;
        }
    }
}

// the newest overlays into `mine` (a drawer's own copies): true when any changed
bool TakeLayers(Layer (&mine)[kLayers], bool (&changed)[kLayers]) {
    bool any = false;
    std::lock_guard<std::mutex> lock(g_lock);
    for (int i = 0; i < kLayers; i++) {
        changed[i] = g_layers[i].version != mine[i].version;
        if (changed[i]) mine[i] = g_layers[i];
        any |= changed[i];
    }
    return any;
}

// GL: the overlays over the bound window framebuffer
void DrawLayersGl(const Layer (&mine)[kLayers], const bool (&changed)[kLayers]) {
    for (int i = 0; i < kLayers; i++)
        if (mine[i].w && mine[i].h)
            glr::DrawOverlay(i, mine[i].px.data(), mine[i].w, mine[i].h, mine[i].x, mine[i].y, kWidth, kHeight,
                             changed[i]);
}

// one line, cut at the screen's edge
int Line(uint32_t* dst, uint32_t stride, int x, int y, const std::string& s, uint32_t color) {
    for (size_t i = 0; i < s.size() && x + 16 <= int(kWidth); i++, x += 16) Glyph(dst, stride, x, y, uint8_t(s[i]), color);
    return y + 18;
}

// Loading's screens: their detail starts with this
constexpr char kCentered = '\x01';

void Centered(uint32_t* dst, uint32_t stride, int y, const std::string& s, uint32_t color, int scale = 1) {
    int x = (int(kWidth) - int(s.size()) * 16 * scale) / 2;
    for (size_t i = 0; i < s.size(); i++, x += 16 * scale) Glyph(dst, stride, x, y, uint8_t(s[i]), color, kWidth, kHeight, scale);
}

void DrawText(uint32_t* dst, uint32_t stride, const std::string& title, const std::string& detail, const std::string& footer) {
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (g_picture.size() == size_t(kWidth) * kHeight) {
            for (uint32_t y = 0; y < kHeight; y++)
                std::copy(g_picture.begin() + size_t(y) * kWidth, g_picture.begin() + size_t(y + 1) * kWidth,
                          dst + size_t(y) * stride);
            return;
        }
    }
    for (uint32_t y = 0; y < kHeight; y++) std::fill(dst + size_t(y) * stride, dst + size_t(y) * stride + kWidth, kBack);
    if (!detail.empty() && detail[0] == kCentered) {
        Centered(dst, stride, 288, title, kTitle, 2);
        Centered(dst, stride, 346, detail.substr(1), kText);
        Centered(dst, stride, int(kHeight) - 72, footer, kGray);
        Centered(dst, stride, int(kHeight) - 48, "A project by SantiBros", kTitle);
        return;
    }
    int y = 32;
    y = Line(dst, stride, 32, y, title, kTitle);
    y = Line(dst, stride, 32, y, std::string(title.size(), '-'), kTitle) + 18;
    size_t start = 0;
    while (start <= detail.size() && y < int(kHeight) - 90) {
        size_t end = detail.find('\n', start);
        if (end == std::string::npos) end = detail.size();
        std::string line = detail.substr(start, end - start);
        // long lines wrap at 76 characters, at a space when there is one, indented as they began
        size_t indent = std::min<size_t>(line.find_first_not_of(" -"), 8);
        if (indent == std::string::npos || indent > 8) indent = 0;
        std::string rest = line;
        do {
            size_t cut = rest.size();
            if (cut > 76) {
                cut = rest.rfind(' ', 76);
                if (cut == std::string::npos || cut <= indent) cut = 76;
            }
            y = Line(dst, stride, 32, y, rest.substr(0, cut), kText);
            rest = rest.size() > cut ? std::string(indent, ' ') + rest.substr(rest[cut] == ' ' ? cut + 1 : cut) : "";
        } while (!rest.empty() && y < int(kHeight) - 90);
        start = end + 1;
    }
    Line(dst, stride, 32, int(kHeight) - 72, footer, kText);
    Line(dst, stride, 32, int(kHeight) - 48, "Spider-Man 2 (Xbox) for Switch - a project by SantiBros", kTitle);
}

// fit the frame's height to the screen, keep its shape, black bars at the sides
void DrawFrame(uint32_t* dst, uint32_t stride, const uint32_t* rgba, uint32_t w, uint32_t h) {
    uint32_t oh = kHeight, ow = std::min<uint32_t>(kWidth, w * kHeight / std::max<uint32_t>(h, 1));
    uint32_t ox = (kWidth - ow) / 2;
    for (uint32_t y = 0; y < kHeight; y++) {
        uint32_t* row = dst + size_t(y) * stride;
        std::fill(row, row + ox, 0xFF000000u);
        std::fill(row + ox + ow, row + kWidth, 0xFF000000u);
        const uint32_t* src = rgba + size_t(std::min(h - 1, y * h / oh)) * w;
        for (uint32_t x = 0; x < ow; x++) row[ox + x] = src[std::min(w - 1, x * w / ow)] | 0xFF000000u;
    }
}

bool InitFramebuffer() {
    if (R_FAILED(framebufferCreate(&g_fb, nwindowGetDefault(), kWidth, kHeight, PIXEL_FORMAT_RGBA_8888, 2))) return false;
    framebufferMakeLinear(&g_fb);
    return true;
}

void CloseGl() {
    glr::ForgetScreenObjects();  // made in this context: made again in the next
    if (g_dk) {
        dkgl::Shutdown();
        g_dk = false;
        g_main_gl = false;
        return;
    }
    if (g_dpy == EGL_NO_DISPLAY) return;
    eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (g_ctx != EGL_NO_CONTEXT) eglDestroyContext(g_dpy, g_ctx);
    if (g_surface != EGL_NO_SURFACE) eglDestroySurface(g_dpy, g_surface);
    eglTerminate(g_dpy);
    g_dpy = EGL_NO_DISPLAY;
    g_ctx = EGL_NO_CONTEXT;
    g_surface = EGL_NO_SURFACE;
    g_main_gl = false;
}

// an OpenGL 4.3 core context on the window (Mesa's nouveau driver), current on the main thread
bool InitGl(std::string& why) {
    // GL errors are not looked at in play: Mesa skips its checks. A program's machine code is made when it is linked,
    // not at its first draw, so the shader list's programs built ahead are really ready
    setenv("MESA_NO_ERROR", "1", 1);
    setenv("ST_DEBUG", "precompile", 1);
    char buf[160];
    auto fail = [&](const char* what) {
        std::snprintf(buf, sizeof buf, "%s (EGL error %X)", what, unsigned(eglGetError()));
        why = buf;
        CloseGl();
        return false;
    };
    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_dpy == EGL_NO_DISPLAY) return fail("no EGL display");
    if (!eglInitialize(g_dpy, nullptr, nullptr)) {
        g_dpy = EGL_NO_DISPLAY;
        return fail("EGL did not start");
    }
    if (!eglBindAPI(EGL_OPENGL_API)) return fail("no OpenGL in EGL");
    // the window only takes the finished picture: the game draws into textures of its own
    const EGLint cfg_attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
                               EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig cfg = nullptr;
    EGLint n = 0;
    if (!eglChooseConfig(g_dpy, cfg_attr, &cfg, 1, &n) || !n) return fail("no EGL config");
    g_surface = eglCreateWindowSurface(g_dpy, cfg, nwindowGetDefault(), nullptr);
    if (g_surface == EGL_NO_SURFACE) return fail("no window surface");
    const EGLint ctx_attr[] = {EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                               EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3, EGL_NONE};
    g_ctx = eglCreateContext(g_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (g_ctx == EGL_NO_CONTEXT) return fail("no OpenGL 4.3 core context");
    if (!eglMakeCurrent(g_dpy, g_surface, g_surface, g_ctx)) return fail("the context did not become current");
    eglSwapInterval(g_dpy, 1);
    const char* missing = nullptr;
    if (!glapi::Load([](const char* name) { return reinterpret_cast<void*>(eglGetProcAddress(name)); }, &missing)) {
        std::snprintf(buf, sizeof buf, "OpenGL function %s missing", missing);
        std::string m = buf;
        CloseGl();
        why = m;
        return false;
    }
    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    std::snprintf(buf, sizeof buf, "GL: %s, %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                  reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    if (major * 10 + minor < 43) {
        std::string m = std::string(buf) + ": older than OpenGL 4.3";
        CloseGl();
        why = m;
        return false;
    }
    why = buf;
    g_main_gl = true;
    g_canvas.assign(size_t(kWidth) * kHeight, kBack);
    return true;
}

// GL through deko3d: the functions from gl/dk_gl.cpp, the window's swapchain made there
bool InitDk(std::string& why) {
    if (!dkgl::Init(why)) return false;
    mkdir("cache", 0777);
    dkgl::SetShaderCache("cache/deko3d.cache");
    const char* missing = nullptr;
    if (!glapi::Load([](const char* name) { return dkgl::GetProcAddress(name); }, &missing)) {
        why = std::string("deko3d: GL function ") + (missing ? missing : "?") + " missing";
        dkgl::Shutdown();
        return false;
    }
    g_dk = true;
    g_main_gl = true;
    why = "deko3d (the Switch's own graphics API, no Mesa)";
    g_canvas.assign(size_t(kWidth) * kHeight, kBack);
    return true;
}

std::string g_dk_why;  // why deko3d did not start, when it was asked for

}  // namespace

void Init(Renderer r) {
    if (g_mode != Mode::None) return;
    std::string why = "not tried (R held at start, or the CPU renderer chosen)";
    if (r == Renderer::Deko3d) {
        std::string dk;
        if (InitDk(dk)) {
            g_info = dk;
            g_mode = Mode::Gl;
            return;
        }
        g_dk_why = dk;
        why = "deko3d: " + dk;
    }
    if (r != Renderer::Cpu) {
        std::string gl;
        if (InitGl(gl)) {
            g_info = r == Renderer::Deko3d ? gl + " (deko3d did not start: " + g_dk_why + ")" : gl;
            g_mode = Mode::Gl;
            return;
        }
        why += why.empty() ? gl : "; " + gl;
    }
    if (InitFramebuffer()) {
        g_info = "framebuffer, CPU renderer (GL: " + why + ")";
        g_mode = Mode::Framebuffer;
    }
}

bool UsingDeko3d() { return g_mode == Mode::Gl && g_dk; }

namespace {
constexpr const char* kDeko3dCheck = "cache/deko3d.check";
bool g_dk_checking = false;
uint64_t g_dk_first_picture = 0;  // when the game first drew, in ns
}  // namespace

bool Deko3dCheckFound() {
    FILE* f = std::fopen(kDeko3dCheck, "rb");
    if (!f) return false;
    std::fclose(f);
    std::remove(kDeko3dCheck);
    return true;
}

void Deko3dCheckStart() {
    mkdir("cache", 0777);
    if (FILE* f = std::fopen(kDeko3dCheck, "wb")) {
        std::fputs("deko3d started; removed once the game has drawn for a minute\n", f);
        std::fclose(f);
        g_dk_checking = true;
    }
}

void Deko3dCheckQuit() {
    if (UsingDeko3d() && dkgl::Failed()) {
        CurrentSettings().deko3d_failed = true;
        SaveSettings();
        LOGW("screen: deko3d reported a GPU error: OpenGL from the next start, until deko3d is chosen again");
    }
    if (g_dk_checking) std::remove(kDeko3dCheck);
    g_dk_checking = false;
}

namespace {
// the renderer's thread, at each frame with the game's picture
void Deko3dCheckFrame() {
    if (!g_dk_checking) return;
    uint64_t now = armTicksToNs(armGetSystemTick());
    if (!g_dk_first_picture) g_dk_first_picture = now;
    if (now - g_dk_first_picture < 60'000'000'000ull || dkgl::Failed()) return;
    std::remove(kDeko3dCheck);
    g_dk_checking = false;
    LOGI("screen: deko3d drew the game for a minute: the check is done");
}
}  // namespace

const std::string& ScreenInfo() { return g_info; }

void Message(const std::string& title, const std::string& detail, const std::string& footer) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_picture.clear();
    g_title = title;
    g_detail = detail;
    g_footer = footer;
    g_text_dirty = true;
}

void Loading(const std::string& title, const std::string& line, const std::string& footer) {
    Message(title, std::string(1, kCentered) + line, footer);
}

void Picture(const Canvas& c) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (c.w == kWidth && c.h == kHeight)
        g_picture = c.px;
    else
        g_picture.clear();
    g_text_dirty = true;
}

void Frame(const uint32_t* rgba, uint32_t w, uint32_t h) {
    if (!w || !h) return;
    std::lock_guard<std::mutex> lock(g_lock);
    g_frame.assign(rgba, rgba + size_t(w) * h);
    g_frame_w = w;
    g_frame_h = h;
    g_frame_dirty = true;
    g_game = true;
}

void Pump() {
    static std::vector<uint32_t> frame;
    static std::string title, detail, footer;
    Mode mode = g_mode;
    if (mode == Mode::Gl) {
        if (!g_main_gl) return;
        if (g_gl_wanted) {
            // the renderer's thread takes the context from here on
            if (!g_dk) eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            g_main_gl = false;
            g_gl_released = true;
            return;
        }
        static Layer mine[kLayers];
        bool changed[kLayers];
        bool layers = TakeLayers(mine, changed), text = false;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            if (g_text_dirty) {
                title = g_title;
                detail = g_detail;
                footer = g_footer;
                g_text_dirty = false;
                text = true;
            }
        }
        if (!text && !layers) return;
        if (text) DrawText(g_canvas.data(), kWidth, title, detail, footer);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glr::DrawImage(g_canvas.data(), kWidth, kHeight, kWidth, kHeight, text);
        DrawLayersGl(mine, changed);
        if (g_dk) {
            dkgl::SwapBuffers();
            // deko3d stopped while the main thread draws (the start, the menu before the game): OpenGL from here on,
            // and at the next starts until deko3d is chosen again in the menus
            if (dkgl::Failed()) {
                LOGW("screen: deko3d stopped: OpenGL from now on, until deko3d is chosen again");
                CurrentSettings().deko3d_failed = true;
                SaveSettings();
                Reinit(Renderer::OpenGl);
                LOGI("screen: %s", g_info.c_str());
                logx::Sync();
            }
        } else {
            eglSwapBuffers(g_dpy, g_surface);
        }
        return;
    }
    if (mode != Mode::Framebuffer) return;
    static uint32_t w = 0, h = 0;
    static Layer mine[kLayers];
    bool changed[kLayers];
    bool layers = TakeLayers(mine, changed);
    bool text = false, game = false;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (g_frame_dirty) {
            frame.swap(g_frame);
            w = g_frame_w;
            h = g_frame_h;
            g_frame_dirty = false;
            game = true;
        } else if (g_text_dirty && !g_game) {
            title = g_title;
            detail = g_detail;
            footer = g_footer;
            text = true;
        }
        g_text_dirty = false;
    }
    if (!text && !game && !layers) return;
    uint32_t stride = 0;
    auto* dst = static_cast<uint32_t*>(framebufferBegin(&g_fb, &stride));
    if (!dst) return;
    stride /= 4;
    // the whole picture each time: the framebuffer's buffers take turns
    if (g_game && !frame.empty())
        DrawFrame(dst, stride, frame.data(), w, h);
    else
        DrawText(dst, stride, title, detail, footer);
    for (const Layer& l : mine)
        if (l.w && l.h) Blend(dst, stride, l);
    framebufferEnd(&g_fb);
}

void Canvas::Reset(uint32_t width, uint32_t height, uint32_t color) {
    w = width;
    h = height;
    px.assign(size_t(w) * h, color);
}

void Canvas::Rect(int x0, int y0, int x1, int y1, uint32_t color) {
    x0 = std::max(x0, 0), y0 = std::max(y0, 0), x1 = std::min(x1, int(w)), y1 = std::min(y1, int(h));
    for (int y = y0; y < y1; y++) std::fill(px.begin() + size_t(y) * w + x0, px.begin() + size_t(y) * w + x1, color);
}

int Canvas::Text(int x, int y, const std::string& s, uint32_t color, int scale) {
    for (size_t i = 0; i < s.size() && x + 16 * scale <= int(w); i++, x += 16 * scale)
        Glyph(px.data(), w, x, y, uint8_t(s[i]), color, w, h, scale);
    return x;
}

int TextWidth(const std::string& s, int scale) { return int(s.size()) * 16 * scale; }

std::string Cp437(const std::string& utf8) {
    struct Map {
        uint32_t cp;
        char c;
    };
    static const Map kMap[] = {
        {0xE1, '\xA0'}, {0xE9, '\x82'}, {0xED, '\xA1'}, {0xF3, '\xA2'}, {0xFA, '\xA3'}, {0xF1, '\xA4'}, {0xD1, '\xA5'},
        {0xFC, '\x81'}, {0xDC, '\x9A'}, {0xC9, '\x90'}, {0xA1, '\xAD'}, {0xBF, '\xA8'}, {0xE7, '\x87'}, {0xC7, '\x80'},
        {0xE0, '\x85'}, {0xE8, '\x8A'}, {0xEC, '\x8D'}, {0xF2, '\x95'}, {0xF9, '\x97'}, {0xE2, '\x83'}, {0xEA, '\x88'},
        {0xEE, '\x8C'}, {0xF4, '\x93'}, {0xFB, '\x96'}, {0xE4, '\x84'}, {0xEB, '\x89'}, {0xEF, '\x8B'}, {0xF6, '\x94'},
        {0xC4, '\x8E'}, {0xD6, '\x99'}, {0xDF, '\xE1'}, {0xB7, '\xFA'}, {0x2019, '\''},  {0x2014, '-'},   {0x2013, '-'},
        {0x2026, '.'},   {0xBA, '\xA7'}, {0xAA, '\xA6'}, {0xAB, '\xAE'}, {0xBB, '\xAF'}, {0xC5, '\x8F'}, {0xE5, '\x86'},
        // made in Font(): Portuguese, French and Italian letters code page 437 lacks
        {0xE3, '\x02'}, {0xF5, '\x03'}, {0xC3, '\x04'}, {0xD5, '\x05'}, {0xC2, '\x06'}, {0xCA, '\x07'}, {0xD4, '\x08'},
        {0xC1, '\x0B'}, {0xCD, '\x0C'}, {0xD3, '\x0E'}, {0xDA, '\x0F'}, {0xC0, '\x10'}, {0xC8, '\x11'}, {0xCC, '\x12'},
        {0xD2, '\x13'}, {0xD9, '\x14'}, {0xCE, '\x15'}, {0xDB, '\x16'}, {0x153, 'o'},
    };
    std::string out;
    for (size_t i = 0; i < utf8.size();) {
        uint8_t c = uint8_t(utf8[i]);
        uint32_t cp = c;
        size_t len = 1;
        if (c >= 0xF0 && i + 3 < utf8.size()) cp = (c & 7u) << 18 | (utf8[i + 1] & 0x3Fu) << 12 | (utf8[i + 2] & 0x3Fu) << 6 | (utf8[i + 3] & 0x3Fu), len = 4;
        else if (c >= 0xE0 && i + 2 < utf8.size()) cp = (c & 15u) << 12 | (utf8[i + 1] & 0x3Fu) << 6 | (utf8[i + 2] & 0x3Fu), len = 3;
        else if (c >= 0xC0 && i + 1 < utf8.size()) cp = (c & 31u) << 6 | (utf8[i + 1] & 0x3Fu), len = 2;
        i += len;
        if (cp < 0x80) {
            out += char(cp);
            continue;
        }
        char m = '?';
        for (const Map& e : kMap)
            if (e.cp == cp) m = e.c;
        out += m;
    }
    return out;
}

void SetOverlay(int layer, const Canvas& c, int x, int y) {
    if (layer < 0 || layer >= kLayers) return;
    std::lock_guard<std::mutex> lock(g_lock);
    Layer& l = g_layers[layer];
    if (!c.w || !c.h) {
        if (!l.w) return;  // already away
        l.px.clear();
        l.w = l.h = 0;
    } else {
        l.px = c.px;
        l.w = c.w;
        l.h = c.h;
        l.x = x;
        l.y = y;
    }
    l.version++;
}

bool ShowingGame() { return g_game; }

void Close() {
    Mode mode = g_mode;
    if (mode == Mode::Framebuffer) framebufferClose(&g_fb);
    // the renderer's thread may still be drawing with the context: only the main thread's own is closed
    if (mode == Mode::Gl && g_main_gl) CloseGl();
    g_mode = Mode::None;
}

void Reinit(Renderer r) {
    LOGI("screen: from %s to the %s renderer", g_info.c_str(),
         r == Renderer::Deko3d ? "deko3d" : r == Renderer::OpenGl ? "OpenGL" : "CPU");
    Close();
    Init(r);
    std::lock_guard<std::mutex> lock(g_lock);
    g_text_dirty = true;  // whatever was on screen, again
}

bool QuitRequested() {
    static PadState pad;
    static bool init = false;
    static uint64_t held_since = 0;
    if (!init) {
        padInitializeDefault(&pad);
        init = true;
    }
    padUpdate(&pad);
    uint64_t b = padGetButtons(&pad);
    if ((b & HidNpadButton_Plus) && (b & HidNpadButton_Minus)) {
        uint64_t now = armTicksToNs(armGetSystemTick());
        if (!held_since) held_since = now;
        return now - held_since > 1'000'000'000ull;
    }
    held_since = 0;
    return false;
}

bool UsingGl() { return g_mode == Mode::Gl; }

bool GlTake() {
    if (g_mode != Mode::Gl) return false;
    g_gl_wanted = true;
    uint64_t start = armTicksToNs(armGetSystemTick());
    bool said = false;
    while (!g_gl_released) {
        svcSleepThread(1'000'000);
        if (!said && armTicksToNs(armGetSystemTick()) - start > 3'000'000'000ull) {
            LOGW("screen: still waiting for the main thread to hand over the GL context");
            said = true;
        }
    }
    // deko3d's context belongs to no thread: whoever calls it, one at a time
    if (g_dk) return true;
    if (!eglMakeCurrent(g_dpy, g_surface, g_surface, g_ctx)) {
        LOGE("screen: the GL context did not become current on the renderer's thread (EGL error %X)", unsigned(eglGetError()));
        return false;
    }
    return true;
}

void GlRelease() {
    if (g_mode == Mode::Gl && !g_dk) eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
}

namespace {
// the renderer's thread: the overlays over the frame it just put on the window
void PresentedLayers() {
    static Layer mine[kLayers];
    bool changed[kLayers];
    TakeLayers(mine, changed);
    DrawLayersGl(mine, changed);
}
void PresentedText(uint32_t draws);
}  // namespace

void GlPresented(uint32_t draws) {
    PresentedText(draws);
    PresentedLayers();
}

namespace {
void PresentedText(uint32_t draws) {
    g_stats.frames.fetch_add(1, std::memory_order_relaxed);
    g_stats.drawn.fetch_add(1, std::memory_order_relaxed);
    g_stats.draws.fetch_add(draws, std::memory_order_relaxed);
    if (g_game) {
        g_stats.shown.fetch_add(1, std::memory_order_relaxed);
        Deko3dCheckFrame();
        return;
    }
    if (draws) {
        // the game's own picture: the status text goes for good
        LOGI("renderer: first picture with %u draws, the status text goes", draws);
        g_game = true;
        g_stats.shown.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    // only clears so far: the newest status text instead of the black frame
    static std::string title, detail, footer;
    static bool drawn_once = false;
    bool dirty = false;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (g_text_dirty) {
            title = g_title;
            detail = g_detail;
            footer = g_footer;
            g_text_dirty = false;
            dirty = true;
        }
    }
    if (dirty) DrawText(g_canvas.data(), kWidth, title, detail, footer);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glr::DrawImage(g_canvas.data(), kWidth, kHeight, kWidth, kHeight, dirty || !drawn_once);
    drawn_once = true;
}
}  // namespace

void GlSwap() {
    if (g_dk) dkgl::SwapBuffers();
    else eglSwapBuffers(g_dpy, g_surface);
}

void GlSwapInterval(uint32_t blanks) {
    if (g_mode != Mode::Gl) return;
    if (g_dk) {
        dkgl::SwapInterval(blanks);
        LOGI("screen: a frame every %u vertical blanks", blanks);
        return;
    }
    if (!eglSwapInterval(g_dpy, EGLint(blanks)))
        LOGW("screen: swap interval %u refused (EGL error %X)", blanks, unsigned(eglGetError()));
    else
        LOGI("screen: a frame every %u vertical blanks", blanks);
}

bool GlFallBackToOpenGl() {
    if (g_mode != Mode::Gl || !g_dk) return false;
    LOGW("screen: the renderer did not start on deko3d: OpenGL through Mesa instead");
    CloseGl();
    std::string why;
    if (!InitGl(why)) {
        LOGE("screen: OpenGL did not start either: %s", why.c_str());
        return false;  // still Mode::Gl, with nothing open: GlFallBack goes to the framebuffer
    }
    // current on this thread, the renderer's: the main thread draws nothing with it any more
    g_main_gl = false;
    g_gl_released = true;
    g_info = why + " (deko3d did not start)";
    return true;
}

void GlFallBack() {
    if (g_mode != Mode::Gl) return;
    LOGW("screen: back to the framebuffer and the CPU renderer");
    CloseGl();
    if (InitFramebuffer()) {
        g_info = "framebuffer, CPU renderer (GL failed)";
        g_mode = Mode::Framebuffer;
    } else {
        LOGE("screen: no framebuffer either, nothing will show");
        g_mode = Mode::None;
    }
}

}  // namespace sw
