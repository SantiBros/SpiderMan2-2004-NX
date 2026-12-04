// GL=1: the test build draws with the GL renderer (gl/) on a headless EGL context (Mesa, llvmpipe without a GPU),
// every frame, into a 1280x720 screen like the Switch's. Paced to 60 frames a second when it keeps up. The picture as
// the Switch's debug menu sets it: XBE_RES=720 or 1080 drawn that tall, XBE_WIDESCREEN=1 the game's 16:9 picture,
// XBE_SIDES=1 to 9 a 4:3 picture's sides blurred, a web, the web in the suit's colours, a 70s or a 2000s CRT TV,
// comic book pages, the skyline at night, newspaper pages, the game's interface; XBE_LETTERBOX=1 (wide) or 2 (close)
// the 16:9 picture letterboxed in the 4:3 one,
// XBE_CRT=1 or 2 the CRT filter, light or strong, XBE_SHARP=1 the sharper upscaling, XBE_ANISO=16 anisotropic
// texture filtering.
// GLCAP=N: every Nth frame's screen saved as cap/gl_<frame>.tga (the 4:3 picture, 960x720, or the whole screen for a
// 16:9 picture or 4:3 with sides); GLCAP_AT="f f ...": those
// frames too. GLREC="from to": the screen's 4:3 picture of those frames into cap/rec.mp4 at 60 frames a second
// (through ffmpeg; with TIMESCALE each frame shows for its blanks, a 30th of a second of the game at this game's pace). Built with -DXBE_GL_HARNESS and
// gl/*.cpp, linked with -lEGL.
#ifdef XBE_GL_HARNESS
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "gl/gl_api.h"
#include "gl/gl_backend.h"
#include "gpu/backend.h"
#include "harness.h"
#include "kernel/kernel.h"
#include "reference_renderer.h"

namespace harness {

namespace {

constexpr uint32_t kScreenW = 1280, kScreenH = 720;

class EglHost final : public glr::Host {
public:
    bool MakeCurrent() override {
        if (ctx_ != EGL_NO_CONTEXT) return eglMakeCurrent(dpy_, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx_);
        setenv("ST_DEBUG", "precompile", 0);  // as the Switch build: programs made when linked
        auto get_display = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
        if (get_display) dpy_ = get_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
        if (!dpy_) dpy_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (!dpy_ || !eglInitialize(dpy_, nullptr, nullptr)) {
            LOGE("gl harness: no EGL display");
            return false;
        }
        eglBindAPI(EGL_OPENGL_API);
        const EGLint cfg_attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE};
        EGLConfig cfg = nullptr;
        EGLint n = 0;
        eglChooseConfig(dpy_, cfg_attr, &cfg, 1, &n);
        const EGLint ctx_attr[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                   EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
        ctx_ = eglCreateContext(dpy_, n ? cfg : EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, ctx_attr);
        if (!ctx_ || !eglMakeCurrent(dpy_, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx_)) {
            LOGE("gl harness: no OpenGL 4.3 core context (EGL error %X)", eglGetError());
            return false;
        }
        const char* missing = nullptr;
        if (!glapi::Load([](const char* name) { return reinterpret_cast<void*>(eglGetProcAddress(name)); }, &missing)) {
            LOGE("gl harness: %s missing", missing);
            return false;
        }
        // the screen: a framebuffer object the size of the Switch's
        glGenTextures(1, &screen_tex_);
        glBindTexture(GL_TEXTURE_2D, screen_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kScreenW, kScreenH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glGenFramebuffers(1, &screen_);
        glBindFramebuffer(GL_FRAMEBUFFER, screen_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, screen_tex_, 0);
        if (const char* r = std::getenv("GLREC")) std::sscanf(r, "%ld %ld", &rec_from_, &rec_to_);
        static const long every = Env("GLCAP");
        every_ = every;
        if (const char* at = std::getenv("GLCAP_AT"))
            for (const char* p = at; *p;) {
                char* q;
                long f = std::strtol(p, &q, 10);
                if (q == p) break;
                at_.insert(f);
                p = q;
            }
        return true;
    }
    void Release() override { eglMakeCurrent(dpy_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); }
    uint32_t ScreenFramebuffer() override { return screen_; }
    void SetSwapInterval(uint32_t blanks) override { blanks_ = blanks; }
    // NOCACHE=1: no shader list, every program built in play as on a first run
    std::string CachePath() override { return Env("NOCACHE") ? std::string() : (app::ExeDir() / "shaders.cache").string(); }
    void ScreenSize(uint32_t& w, uint32_t& h) override {
        w = kScreenW;
        h = kScreenH;
    }
    glr::Picture GetPicture() override {
        static glr::Picture p = [] {
            glr::Picture q;
            q.height = uint32_t(Env("XBE_RES"));
            q.wide = app::Widescreen();
            q.letterbox = q.wide && Env("XBE_LETTERBOX") != 0;
            if (app::WideClose()) q.hud = app::kCloseHud;
            long sides = Env("XBE_SIDES");
            q.sides = sides == 1   ? glr::Picture::Sides::Blur
                      : sides == 2 ? glr::Picture::Sides::Web
                      : sides == 3 ? glr::Picture::Sides::Suit
                      : sides == 4 ? glr::Picture::Sides::Tv
                      : sides == 5 ? glr::Picture::Sides::Tv2000
                      : sides == 6 ? glr::Picture::Sides::Comic
                      : sides == 7 ? glr::Picture::Sides::Skyline
                      : sides == 8 ? glr::Picture::Sides::Newspaper
                      : sides == 9 ? glr::Picture::Sides::Interface
                                   : glr::Picture::Sides::Black;
            q.sharp_movies = Env("XBE_SHARP") != 0;
            q.crt = uint8_t(std::clamp(Env("XBE_CRT"), 0L, 2L));
            q.anisotropy = uint32_t(std::max(1L, Env("XBE_ANISO")));
            return q;
        }();
        // a file "sides" in the run folder holding 0 to 9 changes the sides as XBE_SIDES would (for pictures of each)
        if (FILE* f = std::fopen("sides", "rb")) {
            int n = 0;
            if (std::fscanf(f, "%d", &n) != 1) n = 0;
            std::fclose(f);
            std::remove("sides");
            static const glr::Picture::Sides kSides[] = {
                glr::Picture::Sides::Black, glr::Picture::Sides::Blur,   glr::Picture::Sides::Web,
                glr::Picture::Sides::Suit,  glr::Picture::Sides::Tv,     glr::Picture::Sides::Tv2000,
                glr::Picture::Sides::Comic, glr::Picture::Sides::Skyline, glr::Picture::Sides::Newspaper,
                glr::Picture::Sides::Interface};
            p.sides = kSides[std::clamp(n, 0, 9)];
            LOGI("gl harness: sides %d", n);
        }
        return p;
    }
    // the part of the screen captures keep
    static void CapArea(uint32_t& w, uint32_t& x0) {
        static const bool whole = app::Widescreen() || Env("XBE_SIDES") || Env("XBE_LETTERBOX");
        w = whole ? kScreenW : 960;
        x0 = (kScreenW - w) / 2;
    }
    void Presented(uint32_t drawn) override {
        frames_++;
        g_frames = frames_;
        if (drawn && !shown_) {
            shown_ = true;
            LOGI("renderer: first picture at frame %llu", (unsigned long long)frames_);
        }
        // a file named capnow in the run folder: this frame saved, the file removed (for scripts that play live)
        bool now = false;
        if (frames_ % 4 == 0) {
            std::error_code ec;
            now = std::filesystem::remove(app::ExeDir() / "capnow", ec);
        }
        if ((every_ && frames_ % uint64_t(every_) == 0) || at_.count(long(frames_)) || now) Save();
        if (long(frames_) >= rec_from_ && long(frames_) <= rec_to_) Record();
        if (frames_ % 600 == 0) LOGI("renderer: frame %llu", (unsigned long long)frames_);
        Peek();
    }
    // PEEK="frame address bytes; ...": guest memory logged at that frame, an address written *A read from A first
    void Peek() {
        static const char* e = std::getenv("PEEK");
        if (!e) return;
        for (const char* p = e; *p;) {
            long f = 0;
            char a[32] = {};
            unsigned n = 0;
            int used = 0;
            if (std::sscanf(p, " %ld %31s %u%n", &f, a, &n, &used) < 3) break;
            p += used;
            while (*p == ' ' || *p == ';') p++;
            if (f != long(frames_)) continue;
            bool deref = a[0] == '*';
            uint32_t va = uint32_t(std::strtoul(a + (deref ? 1 : 0), nullptr, 16));
            if (deref) va = kernel::R32(va);
            std::string hex;
            for (unsigned i = 0; i < n; i++) {
                char b[4];
                std::snprintf(b, sizeof b, "%02X", *kernel::GuestByte(va + i));
                hex += b;
                if (i % 4 == 3) hex += ' ';
            }
            LOGI("peek: frame %ld %s = %08X: %s", f, a, va, hex.c_str());
        }
    }
    void Swap() override {
        glFlush();
        // the Switch's pace: a frame every `blanks_` 60ths of a second of the guest's clock at most
        auto due = last_ + std::chrono::nanoseconds(kernel::HostNsFor(16666667 * int64_t(blanks_)));
        auto now = std::chrono::steady_clock::now();
        if (now < due) std::this_thread::sleep_until(due);
        last_ = std::chrono::steady_clock::now();
    }

private:
    // one frame of the recording, piped to ffmpeg as it comes
    void Record() {
        uint32_t w, x0;
        constexpr uint32_t h = 720;
        CapArea(w, x0);
        if (!rec_) {
            std::string cmd = "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s " + std::to_string(w) + "x720 -r 60 -i - -vf vflip "
                              "-c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p \"" +
                              (app::ExeDir() / "cap/rec.mp4").string() + "\"";
            rec_ = popen(cmd.c_str(), "w");
            if (!rec_) {
                LOGE("gl harness: ffmpeg did not start, no recording");
                rec_to_ = -1;
                return;
            }
            LOGI("gl harness: recording frames %ld to %ld", rec_from_, rec_to_);
        }
        std::vector<uint8_t> px(size_t(w) * h * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, screen_);
        glReadPixels(GLint(x0), 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
        // 60 frames a second in the file: a frame shown for two blanks is written twice
        for (uint32_t i = 0; i < std::max<uint32_t>(blanks_, 1); i++) std::fwrite(px.data(), 1, px.size(), rec_);
        if (long(frames_) == rec_to_) {
            pclose(rec_);
            rec_ = nullptr;
            LOGI("gl harness: recording done, cap/rec.mp4");
        }
    }

    // the picture in the middle of the screen, rows top first
    void Save() {
        uint32_t w, x0;
        constexpr uint32_t h = 720;
        CapArea(w, x0);
        std::vector<uint8_t> px(size_t(w) * h * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, screen_);
        glReadPixels(GLint(x0), 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
        char name[64];
        std::snprintf(name, sizeof name, "cap/gl_%05llu.tga", (unsigned long long)frames_);
        FILE* f = std::fopen((app::ExeDir() / name).string().c_str(), "wb");
        if (!f) return;
        uint8_t head[18] = {0, 0, 2};
        head[12] = uint8_t(w), head[13] = uint8_t(w >> 8), head[14] = uint8_t(h), head[15] = uint8_t(h >> 8);
        head[16] = 24;
        head[17] = 0x00;  // bottom row first: the window's rows are GL's
        std::fwrite(head, 1, 18, f);
        std::vector<uint8_t> row(size_t(w) * 3);
        for (uint32_t y = 0; y < h; y++) {
            for (uint32_t x = 0; x < w; x++)
                for (int c = 0; c < 3; c++) row[x * 3 + c] = px[(size_t(y) * w + x) * 4 + c];
            std::fwrite(row.data(), 1, row.size(), f);
        }
        std::fclose(f);
    }

    EGLDisplay dpy_ = EGL_NO_DISPLAY;
    EGLContext ctx_ = EGL_NO_CONTEXT;
    GLuint screen_ = 0, screen_tex_ = 0;
    uint64_t frames_ = 0;
    long every_ = 0;
    std::set<long> at_;
    bool shown_ = false;
    uint32_t blanks_ = 1;
    long rec_from_ = -1, rec_to_ = -2;
    FILE* rec_ = nullptr;
    std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
};

// REFAT="f f ...": those frames drawn by the reference renderer too, into guest memory, saved as cap/ref_<frame>.tga
// beside the GL picture (and with IDMAP=1, cap/ids_<frame>.bin), to compare the two renderers on the same frame
class DualBackend final : public gpu::Backend {
public:
    explicit DualBackend(std::unique_ptr<gpu::Backend> gl) : gl_(std::move(gl)) {
        if (const char* at = std::getenv("REFAT"))
            for (const char* p = at; *p;) {
                char* q;
                long f = std::strtol(p, &q, 10);
                if (q == p) break;
                at_.insert(f);
                p = q;
            }
    }
    bool Init(uint32_t w, uint32_t h) override { return gl_->Init(w, h); }
    void Clear(const gpu::State& s, uint32_t n, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t stencil) override {
        if (ref_) reference::Clear(s, n, rects, flags, color, z, stencil);
        gl_->Clear(s, n, rects, flags, color, z, stencil);
    }
    void Draw(const gpu::State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) override {
        if (ref_) reference::Draw(s, prim, start, count, indices);
        gl_->Draw(s, prim, start, count, indices);
    }
    void Copy(const gpu::Surface& src, const gpu::Surface& dst, uint32_t n, uint32_t rects, uint32_t points) override {
        if (ref_) reference::Copy(src, dst, n, rects, points);
        gl_->Copy(src, dst, n, rects, points);
    }
    void Present(const gpu::Surface& front) override {
        if (ref_) {
            char name[64];
            std::snprintf(name, sizeof name, "cap/ref_%05llu.tga", (unsigned long long)frame_ + 1);
            reference::WriteTga(front, (app::ExeDir() / name).string().c_str());
            uint32_t w = 0, h = 0;
            if (const std::vector<uint16_t>* ids = reference::DrawIds(front, w, h)) {
                std::snprintf(name, sizeof name, "cap/ids_%05llu.bin", (unsigned long long)frame_ + 1);
                if (FILE* f = std::fopen((app::ExeDir() / name).string().c_str(), "wb")) {
                    std::fwrite(&w, 4, 1, f);
                    std::fwrite(&h, 4, 1, f);
                    std::fwrite(ids->data(), 2, ids->size(), f);
                    std::fclose(f);
                }
            }
        }
        gl_->Present(front);
        frame_++;
        ref_ = at_.count(long(frame_) + 1) != 0;  // the next present is number frame_ + 1, as the host counts
        if (ref_) reference::BeginFrame();
    }
    void Sync(uint32_t data, uint32_t size) override { gl_->Sync(data, size); }
    void SyncLate(uint32_t data) override { gl_->SyncLate(data); }
    void Flush() override { gl_->Flush(); }
    void SetGamma(const uint8_t* ramp) override { gl_->SetGamma(ramp); }
    void SetSwapInterval(uint32_t blanks) override { gl_->SetSwapInterval(blanks); }
    void ClearReport() override { gl_->ClearReport(); }
    void GetReport(uint32_t r) override { gl_->GetReport(r); }

private:
    std::unique_ptr<gpu::Backend> gl_;
    std::set<long> at_;
    uint64_t frame_ = 0;
    bool ref_ = false;
};

}  // namespace

std::unique_ptr<gpu::Backend> CreateGlBackend() {
    static EglHost host;
    std::filesystem::create_directories(app::ExeDir() / "cap");
    auto gl = glr::CreateBackend(&host);
    if (std::getenv("REFAT")) return std::make_unique<DualBackend>(std::move(gl));
    return gl;
}

}  // namespace harness
#endif
