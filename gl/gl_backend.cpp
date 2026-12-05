// OpenGL renderer: the SDK's D3D12 renderer (sdk/runtime/gpu/d3d12.cpp) step for step, its render scale too (every
// target the guest size times one scale across and one down, Picture::height), with the GL conventions of gl/glsl.cpp
// (console row order in every target, depth sent as 2z - w).
#include "gl/gl_backend.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <dxgiformat.h>
#if defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#elif defined(__x86_64__)
#include <nmmintrin.h>
#endif

#include "core/log.h"
#include "gl/gl_api.h"
#include "gl/glsl.h"
#include "gpu/shaders.h"
#include "gpu/texture.h"
#include "gpu/vertex.h"
#include "kernel/kernel.h"
#include "reference_renderer.h"
#include "kernel/memory.h"

namespace glr {

std::atomic<uint8_t> g_photo_filter{0};

using namespace gpu;

namespace {

constexpr uint64_t kStaleFrames = 8;  // frames a target may go unused and still be read back
// the GLSL this renderer and gl/glsl.cpp make: a new name whenever any program's text changes (the shader list keeps
// the programs of the last one); "2" is 0.2.0's
constexpr int kShaderGenerator = 4;
constexpr float kDepth24Max = 16777215.0f;
constexpr float kUpscaledMin = 1.01f;   // host texels per console texel past rounding: the target is upscaled
constexpr float kGlowBoxTexels = 3.0f;  // console texels across the box each wide tap averages, as d3d12.cpp's
constexpr float kWideSqueeze = 0.75f;   // what the game draws flat in its 16:9 picture: 4:3 in the middle

// a guest coordinate or size times a scale, as every target's
int ScaledCoord(int v, float k) { return int(std::lround(double(v) * k)); }
uint32_t ScaledSize(uint32_t v, float k) { return std::max<uint32_t>(1, uint32_t(std::lround(double(v) * k))); }

float Bits(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

void Color(uint32_t argb, float* o) {
    o[0] = ((argb >> 16) & 255) / 255.0f;
    o[1] = ((argb >> 8) & 255) / 255.0f;
    o[2] = (argb & 255) / 255.0f;
    o[3] = (argb >> 24) / 255.0f;
}

uint32_t SimpleState(const State& s, uint32_t method) { return s.simple[method >> 2]; }

// D3DCMP_NEVER 0x200 to D3DCMP_ALWAYS 0x207: GL's own values, D3D12's order from 1 for the shader constants
uint32_t CmpIndex(uint32_t v) { return v >= 0x200 && v <= 0x207 ? v - 0x200 : 7; }
GLenum Cmp(uint32_t v) { return GLenum(0x200 + CmpIndex(v)); }

GLenum BlendFactor(uint32_t v) {
    switch (v) {
        case 0: case 1: case 0x300: case 0x301: case 0x302: case 0x303: case 0x304: case 0x305: case 0x306:
        case 0x307: case 0x308: case 0x8001: case 0x8002: case 0x8003: case 0x8004: return GLenum(v);
        default: return GL_ONE;
    }
}

GLenum BlendEquation(uint32_t v) {
    switch (v) {
        case 0x800A: case 0x800B: case 0x8007: case 0x8008: return GLenum(v);
        default: return GL_FUNC_ADD;
    }
}

// D3DSTENCILOP holds GL values
GLenum StencilOp(uint32_t v) {
    switch (v) {
        case 0: case 0x1E01: case 0x1E02: case 0x1E03: case 0x150A: case 0x8507: case 0x8508: return GLenum(v);
        default: return GL_KEEP;
    }
}

// D3DTADDRESS: 1 wrap, 2 mirror, 3 clamp, 4 border, 5 clamp to edge
GLint Address(uint32_t v) {
    switch (v) {
        case 2: return GL_MIRRORED_REPEAT;
        case 3: case 5: return GL_CLAMP_TO_EDGE;
        case 4: return GL_CLAMP_TO_BORDER;
        default: return GL_REPEAT;
    }
}

constexpr uint32_t kFmtD16 = 0x2C, kFmtLinD16 = 0x30;
uint8_t ShadowDepthKind(uint32_t format) { return format == kFmtD16 || format == kFmtLinD16 ? 2 : 1; }

// A change check's hash of guest bytes: every texture a frame draws with is checked once a frame, megabytes, so it
// runs on the processor's CRC32C instructions (8 bytes a cycle from four independent chains, on the Switch's
// Cortex-A57; SSE 4.2 on a PC that has it), else Hash. Only ever compared with itself, never kept.
#if defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)
uint64_t SigHash(const uint8_t* p, size_t n, uint64_t seed) {
    uint32_t a = uint32_t(seed), b = uint32_t(seed >> 32) ^ 0x9E3779B9u, c = ~a, d = ~b;
    size_t i = 0;
    for (; i + 32 <= n; i += 32) {
        uint64_t w[4];
        std::memcpy(w, p + i, 32);
        a = __crc32cd(a, w[0]);
        b = __crc32cd(b, w[1]);
        c = __crc32cd(c, w[2]);
        d = __crc32cd(d, w[3]);
    }
    for (; i < n; i++) a = __crc32cb(a, p[i]);
    return (uint64_t(a ^ __crc32cw(c, d)) << 32 | (b ^ __crc32cw(d, c))) ^ (uint64_t(n) * 0x9E3779B97F4A7C15ull);
}
#elif defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
__attribute__((target("sse4.2"))) uint64_t SigHashCrc(const uint8_t* p, size_t n, uint64_t seed) {
    uint64_t a = uint32_t(seed), b = uint32_t(seed >> 32) ^ 0x9E3779B9u, c = ~a & 0xFFFFFFFF, d = ~b & 0xFFFFFFFF;
    size_t i = 0;
    for (; i + 32 <= n; i += 32) {
        uint64_t w[4];
        std::memcpy(w, p + i, 32);
        a = _mm_crc32_u64(a, w[0]);
        b = _mm_crc32_u64(b, w[1]);
        c = _mm_crc32_u64(c, w[2]);
        d = _mm_crc32_u64(d, w[3]);
    }
    for (; i < n; i++) a = _mm_crc32_u8(uint32_t(a), p[i]);
    return ((a ^ _mm_crc32_u32(uint32_t(c), uint32_t(d))) << 32 | (b ^ _mm_crc32_u32(uint32_t(d), uint32_t(c)))) ^
           (uint64_t(n) * 0x9E3779B97F4A7C15ull);
}
uint64_t SigHash(const uint8_t* p, size_t n, uint64_t seed) {
    static const bool crc = __builtin_cpu_supports("sse4.2");
    return crc ? SigHashCrc(p, n, seed) : Hash(p, n, seed);
}
#else
uint64_t SigHash(const uint8_t* p, size_t n, uint64_t seed) { return Hash(p, n, seed); }
#endif

// MemSig hashes a surface up to kSigWholeMax bytes whole, a bigger one as evenly spaced samples
constexpr uint32_t kSigWholeMax = 65536, kSigSamples = 64, kSigSampleBytes = 64;
uint64_t MemSig(uint32_t data, uint32_t total) {
    const uint8_t* p = static_cast<const uint8_t*>(kernel::HostPtr(data));
    uint64_t sig = Hash(&total, sizeof(total));
    if (total <= kSigWholeMax) return SigHash(p, total, sig);
    for (uint32_t i = 0; i < kSigSamples; i++)
        sig = SigHash(p + uint64_t(total - kSigSampleBytes) * i / (kSigSamples - 1), kSigSampleBytes, sig);
    return sig;
}

// a console surface the renderer draws into
struct Target {
    GLuint tex = 0;
    bool depth = false;
    uint32_t gw = 0, gh = 0;
    uint32_t w = 0, h = 0;  // the texture's: the guest size times the render scale
    uint32_t data = 0, bytes = 0, pitch = 0, format = 0;  // guest memory: virtual address, size, row pitch, D3DFORMAT
    uint64_t epoch = 0, sig = 0;  // last lock seen, guest memory as last matched
    uint64_t checked = 0;         // frame + 1 its memory was last compared with sig
    bool drawn = false;           // the GPU wrote it since the last read-back
    std::vector<uint8_t> read;    // what Sync left in guest memory, BGRA rows packed
    GLuint fb = 0;                // copy read by draws that sample the target they render to
    uint64_t writes = 0;          // depth: draws and clears on it, to know when its colour view is old
    GLuint zcolour = 0, zcolour_fbo = 0;  // depth: its words as A8R8G8B8, for draws that read them as colour
    uint64_t zcolour_writes = ~0ull;
};

// MemSig samples a big surface and misses small writes (XFONT text): after a Sync every byte is compared
bool Changed(const Target& t) {
    if (t.drawn || t.read.empty() || t.depth) return false;
    const uint8_t* p = static_cast<const uint8_t*>(kernel::HostPtr(t.data));
    uint32_t row = t.gw * 4;
    for (uint32_t y = 0; y < t.gh; y++)
        if (std::memcmp(p + size_t(y) * t.pitch, &t.read[size_t(y) * row], row)) return true;
    return false;
}

// Guest memory changed under a target without a lock: the title loaded a texture where a target was (the memory
// freed and given out again), and those bytes are the surface now. Once a frame per target, before it is drawn into
// or read: the GPU never changes guest memory, so any change since the target last matched it is the CPU's.
bool CpuOverwrote(Target& t, uint64_t frame) {
    if (t.depth || t.checked == frame + 1) return false;
    t.checked = frame + 1;
    uint64_t sig = MemSig(t.data, t.bytes);
    if (sig == t.sig) return false;
    t.sig = sig;
    LOG_FIRST(16, "gl: guest memory under target %08X (%ux%u) changed without a lock: the CPU's bytes win", t.data, t.gw, t.gh);
    return true;
}

// a lock alone proves nothing, reads lock too: only changed bytes mean the CPU wrote it
bool LatchCpuWrite(Target& t) {
    uint64_t e = DirtyEpoch(t.data);
    if (e <= t.epoch) return false;
    t.epoch = e;
    uint64_t sig = MemSig(t.data, t.bytes);
    if (sig == t.sig && !Changed(t)) return false;
    t.sig = sig;
    return true;
}

struct Tex {
    GLuint tex = 0;
    GLenum kind = GL_TEXTURE_2D;
    TextureDesc d;
    uint32_t levels = 1;
    uint64_t sig = 0, frame = 0, palette = 0;
    uint64_t full = 0;  // GLVERIFY: every byte's hash at the upload
};

// a P8 texture's palette: its colours, their address (part of the texture's key) and their hash, all 0 without one
struct StagePalette {
    uint32_t colours[256] = {};
    uint32_t va = 0;
    uint64_t hash = 0;
};

void ReadStagePalette(const State& s, int stage, const TextureDesc& d, StagePalette& palette) {
    if (d.format != 0x0B || !s.palettes[size_t(stage)]) return;
    uint32_t header = s.palettes[size_t(stage)];
    palette.va = mem::VirtualFromPhysical(kernel::R32(header + 4));
    uint32_t size_code = kernel::R32(header) >> 30;
    std::memcpy(palette.colours, kernel::HostPtr(palette.va), (256u >> size_code) * 4);
    palette.hash = Hash(palette.colours, sizeof(palette.colours));
}

TexKind TextureKind(const TextureDesc& d) {
    if (d.cube) return kTexCube;
    if (d.depth > 1) return kTex3D;
    return kTex2D;
}

// a draw's four texture stages
struct DrawTextures {
    TexInfo info[4];
    GLuint tex[4] = {};
    GLenum kind[4] = {GL_TEXTURE_2D, GL_TEXTURE_2D, GL_TEXTURE_2D, GL_TEXTURE_2D};
    bool rt[4] = {};       // stage samples a render target
    uint32_t levels[4] = {1, 1, 1, 1};
    float wide[4][2] = {};  // kTexWide: host texels per console texel across and down
    bool movie = false;     // a stage samples a movie frame (YUY2 or UYVY)
    bool movie_fill = false;  // in the 16:9 picture that movie fills the width (MovieFit)
};

// a draw's shaders
struct DrawShaders {
    bool prog = false;  // a vertex program, else the fixed function pipeline
    bool quad = false;
    bool fixed_transform = false;
    FixedKey fk;
    uint64_t vkey = 0, pkey = 0;
};

constexpr uint32_t kQuadVertices = 6;

DrawShaders ClassifyShaders(const State& s, const Assembled& a, uint32_t count) {
    DrawShaders sh;
    sh.prog = (s.vs_handle & 1) && s.vs && !s.vs->program.empty();
    bool points = a.topology == Topology::Points;
    sh.quad = count <= kQuadVertices && !s.rs[kRsZEnable] && !points;
    sh.fixed_transform = !sh.prog && !a.pretransformed;
    if (!sh.prog) sh.fk = MakeFixedKey(s);
    return sh;
}

uint64_t VertexKey(const State& s, const Assembled& a, const DrawShaders& sh) {
    if (sh.prog && !s.vs->hash) s.vs->hash = Hash(s.vs->program.data(), s.vs->program.size() * 4) | 1;
    uint64_t seed = sh.prog ? s.vs->hash ^ a.regs : Hash(&s.vs_handle, 4, a.regs | 0x10000);
    uint64_t vkey = Hash(&a.decode, 8, seed);
    if (!sh.prog && a.pretransformed) vkey ^= 0x5A5A;
    if (sh.quad) vkey ^= 0xC3C30000;
    if (!sh.prog) vkey = Hash(&sh.fk, sizeof(sh.fk), vkey);
    return vkey;
}

// table mode none under a vertex program: oFog is the blend factor, passed on as linear fog from 1 to 0
void FillFogConstants(const State& s, bool vertex_program, DrawConstants& c) {
    if (!s.rs[kRsFogEnable]) return;
    if (vertex_program && s.rs[kRsFogTableMode] == 0) {
        c.fog[0] = 1.0f;
        c.fog[1] = 0.0f;
        c.fog[2] = 0.0f;
        c.fog[3] = 3.0f;
        return;
    }
    c.fog[0] = Bits(s.rs[kRsFogStart]);
    c.fog[1] = Bits(s.rs[kRsFogEnd]);
    c.fog[2] = Bits(s.rs[kRsFogDensity]);
    c.fog[3] = float(s.rs[kRsFogTableMode]);
}

void FillSurfaceConstants(const State& s, uint32_t gw, uint32_t gh, DrawConstants& c) {
    // screen space: the target in the title's pixels, a sample each in multisample mode 1X
    c.surf[0] = float(gw) / float(s.aa_x);
    c.surf[1] = float(gh) / float(s.aa_y);
    c.surf[2] = 1.0f / s.zscale;
    Color(s.rs[kRsFogColor], c.fog_color);
    c.misc[0] = float(SimpleState(s, kMAlphaRef) & 0xFF);
    c.misc[1] = SimpleState(s, kMAlphaTestEnable) ? float(CmpIndex(SimpleState(s, kMAlphaFunc))) : 7.0f;
    c.misc[2] = float(CmpIndex(s.rs[kRsShadowFunc]));
    c.misc[3] = s.rs[kRsSpecularEnable] ? 1.0f : 0.0f;
}

void FillCombinerConstants(const State& s, DrawConstants& c) {
    for (int i = 0; i < 8; i++) {
        Color(SimpleState(s, kMPsConstant0 + i * 4), c.pc[i * 2]);
        Color(SimpleState(s, kMPsConstant1 + i * 4), c.pc[i * 2 + 1]);
    }
    Color(SimpleState(s, kMPsFinalConstant0), c.pc[16]);
    Color(SimpleState(s, kMPsFinalConstant1), c.pc[17]);
    Color(s.rs[kRsTextureFactor], c.tfactor);
}

void MatMul(const float* x, const float* y, float* o) {
    for (int r = 0; r < 4; r++)
        for (int col = 0; col < 4; col++)
            o[r * 4 + col] = x[r * 4] * y[col] + x[r * 4 + 1] * y[4 + col] + x[r * 4 + 2] * y[8 + col] + x[r * 4 + 3] * y[12 + col];
}

void Transpose(const float* m, float* o) {
    for (int r = 0; r < 4; r++)
        for (int col = 0; col < 4; col++) o[col * 4 + r] = m[r * 4 + col];
}

void InverseTranspose3x3(const float* wv, float* n) {
    float det = wv[0] * (wv[5] * wv[10] - wv[6] * wv[9]) - wv[1] * (wv[4] * wv[10] - wv[6] * wv[8]) + wv[2] * (wv[4] * wv[9] - wv[5] * wv[8]);
    float id = det != 0 ? 1.0f / det : 0.0f;
    for (int r = 0; r < 3; r++)
        for (int col = 0; col < 3; col++) {
            int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (col + 1) % 3, c2 = (col + 2) % 3;
            n[r * 4 + col] = (wv[r1 * 4 + c1] * wv[r2 * 4 + c2] - wv[r1 * 4 + c2] * wv[r2 * 4 + c1]) * id;
        }
}

void FillTransformConstants(const State& s, uint32_t gw, uint32_t gh, DrawConstants& c) {
    float wv[16], wvp[16];
    MatMul(s.transforms[256].data(), s.transforms[2].data(), wv);
    MatMul(wv, s.transforms[3].data(), wvp);
    const auto& v = s.viewport;
    float sx = float(v.w) / gw, sy = float(v.h) / gh;
    float ox = (2.0f * v.x + v.w) / gw - 1, oy = 1 - (2.0f * v.y + v.h) / gh;
    float vpm[16] = {sx, 0, 0, 0, 0, sy, 0, 0, 0, 0, v.max_z - v.min_z, 0, ox, oy, v.min_z, 1};
    float full[16];
    MatMul(wvp, vpm, full);
    Transpose(full, c.wvp);
    Transpose(wv, c.wv);
    float n[16] = {};
    InverseTranspose3x3(wv, n);
    Transpose(n, c.wvn);
    for (int t = 0; t < 4; t++) Transpose(s.transforms[16 + size_t(t)].data(), c.tm[t]);
}

// D3DLIGHT8 as floats: Type, Diffuse[4], Specular[4], Ambient[4], Position[3], Direction[3], Range, Falloff,
// Attenuation0 to 2, Theta, Phi
void LightToView(const std::array<uint32_t, 26>& l, const float* vm, float (&o)[7][4]) {
    float f[26];
    std::memcpy(f, l.data(), sizeof(f));
    for (int j = 0; j < 4; j++) {
        o[0][j] = f[1 + j];
        o[1][j] = f[5 + j];
        o[2][j] = f[9 + j];
    }
    const float *pos = f + 13, *dir = f + 16;
    for (int j = 0; j < 3; j++) {
        o[3][j] = pos[0] * vm[j] + pos[1] * vm[4 + j] + pos[2] * vm[8 + j] + vm[12 + j];
        o[4][j] = dir[0] * vm[j] + dir[1] * vm[4 + j] + dir[2] * vm[8 + j];
    }
    o[3][3] = f[19];
    o[4][3] = f[20];
    o[5][0] = f[21];
    o[5][1] = f[22];
    o[5][2] = f[23];
    o[6][0] = std::cos(f[24] * 0.5f);
    o[6][1] = std::cos(f[25] * 0.5f);
}

void FillLightConstants(const State& s, const FixedKey& fk, DrawConstants& c) {
    std::memcpy(c.mat, s.material.data(), sizeof(float) * 16);
    c.mat[4][0] = s.material[16];
    Color(s.rs[kRsAmbient], c.amb);
    const float* vm = s.transforms[2].data();
    for (int i = 0; i < 8; i++)
        if ((fk.types >> (i * 2)) & 3) LightToView(s.lights[size_t(i)], vm, c.lt[i]);
}

// a buffer written front to back, started over (orphaned) when full
// The draws' vertices, indices and constants, written once and read by the GPU once. With persistent mapping
// (GL 4.4 or ARB_buffer_storage) the buffer is mapped for good and written in place, in quarters: a fence after the
// draws of a quarter, waited for before that quarter is written again. Without it, each write maps its range
// unsynchronized and a full ring is orphaned.
struct Ring {
    static constexpr int kParts = 4;
    GLuint buf = 0;
    GLenum target = GL_ARRAY_BUFFER;
    size_t size = 0, pos = 0;
    uint64_t lap = 0;        // times round; data of this lap stays where it is
    uint8_t* map = nullptr;  // persistent
    GLsync fence[kParts] = {};
    int part = 0;

    void Init(GLenum t, size_t n, bool persistent) {
        target = t;
        Make(n, persistent);
    }
    void Make(size_t n, bool persistent) {
        size = n;
        pos = 0;
        part = 0;
        for (GLsync& f : fence)
            if (f) glDeleteSync(f), f = nullptr;
        glGenBuffers(1, &buf);
        glBindBuffer(target, buf);
        map = nullptr;
        if (persistent) {
            constexpr GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
            glBufferStorage(target, GLsizeiptr(size), nullptr, flags);
            map = static_cast<uint8_t*>(glMapBufferRange(target, 0, GLsizeiptr(size), flags));
            if (map) return;
            LOG_FIRST(1, "gl: no persistent buffer mapping, mapping each write");
            glDeleteBuffers(1, &buf);
            glGenBuffers(1, &buf);
            glBindBuffer(target, buf);
        }
        glBufferData(target, GLsizeiptr(size), nullptr, GL_STREAM_DRAW);
    }
    // persistent: the quarter being left gets a fence, the next one is waited for
    void Advance() {
        if (fence[part]) glDeleteSync(fence[part]);
        fence[part] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        part = (part + 1) % kParts;
        if (fence[part]) {
            glClientWaitSync(fence[part], GL_SYNC_FLUSH_COMMANDS_BIT, 2'000'000'000ull);
            glDeleteSync(fence[part]);
            fence[part] = nullptr;
        }
    }
    // data put at `at` in lap `l` can be drawn from again
    bool Live(size_t at, uint64_t l) const { return l == lap && (!map || at / (size / kParts) == size_t(part)); }
    // where p landed
    size_t Put(const void* p, size_t n, size_t align) {
        pos = (pos + align - 1) / align * align;
        if (map) {
            if (n > size / kParts) {  // bigger than a quarter: a new, bigger ring (the old one lives while the GPU reads it)
                glDeleteBuffers(1, &buf);
                Make(std::max(size * 2, (n + align) * kParts * 2), true);
                lap++;
            } else if (pos + n > size) {
                do Advance();
                while (part != 0);
                pos = 0;
                lap++;
            }
            while (size_t(part) != (pos + n - 1) / (size / kParts)) Advance();
            std::memcpy(map + pos, p, n);
        } else {
            glBindBuffer(target, buf);
            if (n > size) {  // bigger than the ring: the ring grows
                size = n * 2;
                glBufferData(target, GLsizeiptr(size), nullptr, GL_STREAM_DRAW);
                pos = 0;
                lap++;
            } else if (pos + n > size) {
                glBufferData(target, GLsizeiptr(size), nullptr, GL_STREAM_DRAW);
                pos = 0;
                lap++;
            }
            void* m = glMapBufferRange(target, GLintptr(pos), GLsizeiptr(n), GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
            if (m) {
                std::memcpy(m, p, n);
                glUnmapBuffer(target);
            } else {
                glBufferSubData(target, GLintptr(pos), GLsizeiptr(n), p);
            }
        }
        size_t at = pos;
        pos += n;
        return at;
    }
};

// GL state as the draws last left it, so a draw changes only what differs. All bytes 0xFF when unknown (an invalid
// enum, -1, NaN: never equal to what a draw wants); whatever else touches this state calls Forget.
struct StateCache {
    GLint vp[4], sc[4];
    int8_t scissor, blend, depth, stencil, poffset, cull;
    GLenum bsrc, bdst, beq;
    float bcolor[4];
    GLboolean cmask[4];
    GLenum zfunc;
    GLboolean zmask;
    GLenum sfunc;
    GLint sref;
    GLuint smask, swmask;
    GLenum sfail, szfail, spass;
    float pfactor, punits;
    GLenum front, cullface, poly;
    GLuint program;
    GLint active;
    GLuint tex[4][3];  // per unit: 2D, cube, 3D
    GLuint sampler[4];
    // the input registers' layout: registers, decodes and the elements of those registers
    struct Layout {
        uint16_t regs;
        uint64_t decode;
        VertexElement el[16];
    } layout;
    GLuint ibuf;
    GLuint ubo_buf[2];
    GLintptr ubo_at[2];

    StateCache() { Forget(); }
    void Forget() { std::memset(static_cast<void*>(this), 0xFF, sizeof(*this)); }
};

// D3D's vertex formats, as the SDK's assembler names them in DXGI terms, in GL's attribute terms. 3 component
// elements read as 4 get size 3 here: GL fills w with 1. NORMPACKED3 stays a uint for the shader to unpack.
struct AttribFormat {
    GLint size = 4;
    GLenum type = GL_FLOAT;
    GLboolean normalized = GL_FALSE;
    bool integer = false;
};
AttribFormat GlFormat(uint8_t format, uint32_t decode) {
    AttribFormat f;
    switch (format) {
        case DXGI_FORMAT_R32_FLOAT: f.size = 1; break;
        case DXGI_FORMAT_R32G32_FLOAT: f.size = 2; break;
        case DXGI_FORMAT_R32G32B32_FLOAT: f.size = 3; break;
        case DXGI_FORMAT_B8G8R8A8_UNORM: f = {GL_BGRA, GL_UNSIGNED_BYTE, GL_TRUE, false}; break;
        case DXGI_FORMAT_R16_SNORM: f = {1, GL_SHORT, GL_TRUE, false}; break;
        case DXGI_FORMAT_R16G16_SNORM: f = {2, GL_SHORT, GL_TRUE, false}; break;
        case DXGI_FORMAT_R16G16B16A16_SNORM: f = {4, GL_SHORT, GL_TRUE, false}; break;
        case DXGI_FORMAT_R8_UNORM: f = {1, GL_UNSIGNED_BYTE, GL_TRUE, false}; break;
        case DXGI_FORMAT_R8G8_UNORM: f = {2, GL_UNSIGNED_BYTE, GL_TRUE, false}; break;
        case DXGI_FORMAT_R8G8B8A8_UNORM: f = {4, GL_UNSIGNED_BYTE, GL_TRUE, false}; break;
        case DXGI_FORMAT_R16_SINT: f = {1, GL_SHORT, GL_FALSE, false}; break;
        case DXGI_FORMAT_R16G16_SINT: f = {2, GL_SHORT, GL_FALSE, false}; break;
        case DXGI_FORMAT_R16G16B16A16_SINT: f = {4, GL_SHORT, GL_FALSE, false}; break;
        case DXGI_FORMAT_R32_UINT: f = {1, GL_UNSIGNED_INT, GL_FALSE, true}; break;
        default: break;  // R32G32B32A32_FLOAT, the converted vertices
    }
    if (decode == kDecodeW1 || decode == kDecodeIntW1) f.size = 3;
    return f;
}

template <typename T>
bool Changed(T& cur, T v) {
    if (cur == v) return false;
    cur = v;
    return true;
}

using Clock = std::chrono::steady_clock;
double Ms(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

// where a frame's time goes, logged every few seconds: what the Switch's renderer costs
struct Perf {
    double draw = 0, assemble = 0, textures = 0, shaders = 0, upload = 0, submit = 0, present = 0, sync = 0, clear = 0, report = 0;
    double swap = 0, warm = 0, squeeze = 0;
    // a draw's parts: its targets and shaders' keys, its textures' checks, its program, the GL state, the constants,
    // the texture and sampler bindings
    double d_setup = 0, d_tex = 0, d_prog = 0, d_state = 0, d_consts = 0, d_bind = 0;
    double t_feedback = 0, t_guest = 0;  // of the textures' checks: copies of the target drawn into, guest textures
    uint64_t feedbacks = 0;
    uint64_t draws = 0, verts = 0, texups = 0, texup_bytes = 0, newtex = 0, programs = 0, syncs = 0, targets = 0, reports = 0;
    uint64_t hitches = 0, warmed = 0, zcolours = 0, boxes = 0, box_hits = 0;
    double gpu = 0;          // the GPU's own time for the frames measured (timer queries), and how many
    uint64_t gpu_frames = 0;
};

GLuint Compile(GLenum type, const std::string& src) {
    GLuint sh = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(sh, 1, &p, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        LOG_FIRST(8, "gl: %s shader failed: %s", type == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
        static int dumped = 0;
        if (dumped++ < 4) LOGE("%s", src.c_str());
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint Link(GLuint vs, GLuint fs) {
    if (!vs || !fs) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOG_FIRST(8, "gl: program link failed: %s", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// The programs built in earlier runs, as their GLSL, in one file beside the game's saves: built again from the start,
// a few each frame while little is drawn, so a program is ready before the game first draws with it. The Switch's
// Mesa has no binary shader cache, and a program built in the middle of play is a stutter.
class ShaderList {
public:
    // name: the list's header line (the shader generator's version). older_generator(line): the shader generator of an
    // earlier header line's list, 0 a list to start over; its programs are kept, those of an earlier generator than this one
    // with their text changed by edits_since(it) (what the GLSL changed since: each from replaced by its to, in order)
    using Edits = std::vector<std::pair<std::string, std::string>>;
    void Open(const std::string& path, const std::string& name, int generator, const std::function<int(const std::string&)>& older_generator,
              const std::function<Edits(int)>& edits_since) {
        if (path.empty()) return;
        path_ = path;
        const std::string head = name + "\n";
        std::string all;
        if (FILE* f = std::fopen(path.c_str(), "rb")) {
            char buf[65536];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) all.append(buf, n);
            std::fclose(f);
        }
        bool same = all.compare(0, head.size(), head) == 0, older = false;
        size_t eol = all.find('\n');
        int kind = same || eol == std::string::npos ? 0 : older_generator(all.substr(0, eol));
        if (kind) {
            const Edits edits = kind < generator ? edits_since(kind) : Edits{};
            const std::string old_head = all.substr(0, eol + 1);
            older = true;
            std::string kept = head;
            size_t at = old_head.size(), changed = 0, programs = 0;
            for (;;) {
                size_t vl = 0, fl = 0;
                int used = 0;
                if (at >= all.size() || std::sscanf(all.c_str() + at, "@program %zu %zu\n%n", &vl, &fl, &used) != 2 || !used) break;
                at += size_t(used);
                if (at + vl + fl > all.size()) break;
                std::string vs = all.substr(at, vl), fs = all.substr(at + vl, fl);
                for (const auto& [from, to] : edits) {
                    for (size_t p = vs.find(from); p != std::string::npos; p = vs.find(from, p + to.size()))
                        vs.replace(p, from.size(), to), changed++;
                    for (size_t p = fs.find(from); p != std::string::npos; p = fs.find(from, p + to.size()))
                        fs.replace(p, from.size(), to), changed++;
                }
                char h[64];
                std::snprintf(h, sizeof h, "@program %zu %zu\n", vs.size(), fs.size());
                kept += h + vs + fs;
                programs++;
                at += vl + fl;
            }
            all = std::move(kept);
            LOGI("gl: the shader list of an earlier version or driver is kept: %zu programs of shader generator %d, %zu changes for "
                 "this one's", programs, kind, changed);
        }
        if (same || older) {
            size_t at = head.size();
            for (;;) {
                size_t vl = 0, fl = 0;
                int used = 0;
                if (at >= all.size() || std::sscanf(all.c_str() + at, "@program %zu %zu\n%n", &vl, &fl, &used) != 2 || !used) break;
                at += size_t(used);
                if (at + vl + fl > all.size()) break;  // cut short by a crash or a full card: the rest is dropped
                pending_.emplace_back(all.substr(at, vl), all.substr(at + vl, fl));
                known_.insert({Hash(all.data() + at, vl), Hash(all.data() + at + vl, fl)});
                at += vl + fl;
            }
            valid_ = at;
        }
        // a list from another driver or shader generator, or one cut short, starts over from what reads whole
        if (!same || valid_ < all.size()) {
            if (FILE* f = std::fopen(path.c_str(), "wb")) {
                if (same || older) std::fwrite(all.data(), 1, valid_, f);
                else std::fwrite(head.data(), 1, head.size(), f);
                std::fclose(f);
            }
            if (!same && !older) pending_.clear(), known_.clear();
        }
        LOGI("gl: shader list %s: %zu programs to build ahead", path.c_str(), pending_.size());
    }
    bool Next(std::string& vs, std::string& fs) {
        if (next_ >= pending_.size()) {
            if (!pending_.empty()) pending_.clear(), pending_.shrink_to_fit();
            return false;
        }
        vs = std::move(pending_[next_].first);
        fs = std::move(pending_[next_].second);
        next_++;
        return true;
    }
    size_t Left() const { return pending_.size() - std::min(next_, pending_.size()); }
    void Add(uint64_t vh, const std::string& vs, uint64_t fh, const std::string& fs) {
        if (path_.empty() || !known_.insert({vh, fh}).second) return;
        char head[64];
        std::snprintf(head, sizeof head, "@program %zu %zu\n", vs.size(), fs.size());
        out_ += head;
        out_ += vs;
        out_ += fs;
    }
    // written at most once a second, from the end of a frame
    void Flush(bool now = false) {
        if (out_.empty() || path_.empty()) return;
        auto t = Clock::now();
        if (!now && t - last_flush_ < std::chrono::seconds(1)) return;
        last_flush_ = t;
        if (FILE* f = std::fopen(path_.c_str(), "ab")) {
            std::fwrite(out_.data(), 1, out_.size(), f);
            std::fclose(f);
        }
        out_.clear();
    }

private:
    std::string path_, out_;
    std::vector<std::pair<std::string, std::string>> pending_;
    size_t next_ = 0, valid_ = 0;
    std::set<std::pair<uint64_t, uint64_t>> known_;
    Clock::time_point last_flush_ = Clock::now();
};

// the full screen passes: an image to the screen through the gamma ramp, a depth copy
const char* kBlitFragment = R"(#version 430 core
in vec2 uv;
layout(binding = 0) uniform sampler2D img;
layout(binding = 1) uniform sampler2D lut;
uniform vec4 opts;  // x gamma, y keep alpha, z flip rows
layout(location = 0) out vec4 o;
void main() {
    vec2 t = vec2(uv.x, opts.z > 0.0 ? 1.0 - uv.y : uv.y);
    vec4 c = texture(img, t);
    // the gamma ramp's entry for each channel's 8 bit value, read exactly (sampled at 1.0 the ramp would wrap)
    if (opts.x > 0.0) {
        ivec3 i = clamp(ivec3(c.rgb * 255.0 + 0.5), ivec3(0), ivec3(255));
        c.rgb = vec3(texelFetch(lut, ivec2(i.r, 0), 0).r, texelFetch(lut, ivec2(i.g, 0), 0).g, texelFetch(lut, ivec2(i.b, 0), 0).b);
    }
    o = vec4(c.rgb, opts.y > 0.0 ? c.a : 1.0);
}
)";
// the frame onto the screen: rows flipped, through the gamma ramp, bilinear, an n x n box of bilinear taps when it
// is drawn smaller (a 1080 picture on a 720 screen), Catmull-Rom when it is magnified and the picture is to be sharp
const char* kPresentFragment = R"(#version 430 core
in vec2 uv;
layout(binding = 0) uniform sampler2D img;
layout(binding = 1) uniform sampler2D lut;
uniform vec4 opts;  // x gamma, y filter (0 bilinear, 1 box, 2 Catmull-Rom), z box taps per axis
uniform vec4 step;  // xy: a screen pixel in uv; w the letterboxed picture's share of the height (0: none)
layout(location = 0) out vec4 o;
vec4 bicubic(vec2 uv) {
    vec2 size = vec2(textureSize(img, 0)), p = uv * size - 0.5, f = fract(p), c = floor(p) + 0.5;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    vec2 a = (c - 1.0) / size, b = (c + w2 / w12) / size, d = (c + 2.0) / size;
    vec4 r = (textureLod(img, vec2(a.x, a.y), 0.0) * w0.x + textureLod(img, vec2(b.x, a.y), 0.0) * w12.x + textureLod(img, vec2(d.x, a.y), 0.0) * w3.x) * w0.y;
    r += (textureLod(img, vec2(a.x, b.y), 0.0) * w0.x + textureLod(img, vec2(b.x, b.y), 0.0) * w12.x + textureLod(img, vec2(d.x, b.y), 0.0) * w3.x) * w12.y;
    r += (textureLod(img, vec2(a.x, d.y), 0.0) * w0.x + textureLod(img, vec2(b.x, d.y), 0.0) * w12.x + textureLod(img, vec2(d.x, d.y), 0.0) * w3.x) * w3.y;
    return clamp(r, 0.0, 1.0);
}
void main() {
    vec2 t = vec2(uv.x, 1.0 - uv.y), px = step.xy;
    // letterboxed: the picture in the middle band, black above and below
    float inside = 1.0;
    if (step.w > 0.0) {
        float y = (uv.y - 0.5) / step.w + 0.5;
        inside = (y >= 0.0 && y <= 1.0) ? 1.0 : 0.0;
        t.y = 1.0 - clamp(y, 0.0, 1.0);
        px.y /= step.w;
    }
    vec4 c;
    if (opts.y == 2.0) {
        c = bicubic(t);
    } else if (opts.y == 1.0) {
        int n = int(opts.z);
        c = vec4(0.0);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) c += textureLod(img, t + px * ((vec2(x, y) + 0.5) / float(n) - 0.5), 0.0);
        c /= float(n * n);
    } else {
        c = textureLod(img, t, 0.0);
    }
    // the gamma ramp's entry for each channel's 8 bit value, read exactly (sampled at 1.0 the ramp would wrap)
    if (opts.x > 0.0) {
        ivec3 i = clamp(ivec3(c.rgb * 255.0 + 0.5), ivec3(0), ivec3(255));
        c.rgb = vec3(texelFetch(lut, ivec2(i.r, 0), 0).r, texelFetch(lut, ivec2(i.g, 0), 0).g, texelFetch(lut, ivec2(i.b, 0), 0).b);
    }
    o = vec4(c.rgb * inside, 1.0);
}
)";
// the same with a CRT's look: the CRT filter (crt.x 1 light, 2 strong) and the TV sides' tube (opts.w); a program of its
// own, so the picture without them costs what it did before
const char* kPresentCrtFragment = R"(#version 430 core
in vec2 uv;
layout(binding = 0) uniform sampler2D img;
layout(binding = 1) uniform sampler2D lut;
uniform vec4 opts;  // x gamma, y filter (0 bilinear, 1 box, 2 Catmull-Rom), z box taps per axis, w 1: a CRT's tube
uniform vec4 step;  // xy: a screen pixel in uv; z the scanlines' period in screen pixels
uniform vec4 crt;   // x the CRT filter: 0 off, 1 light, 2 strong; y photo mode's filter (photoFilter); z the
                    // letterboxed picture's share of the height (0: none)
layout(location = 0) out vec4 o;
// photo mode's filters (crt.y): 1 black and white, 2 sepia, 3 comic (flat colours, ink lines, halftone dots),
// 4 vintage film, 5 noir, 6 vivid
vec3 photoFilter(vec3 c, vec2 t, vec2 u) {
    float f = crt.y;
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    vec2 e = u * 2.0 - 1.0;
    float vig = 1.0 - smoothstep(0.6, 1.5, length(e * vec2(1.0, 0.85)));
    if (f == 1.0) return vec3(clamp((l - 0.5) * 1.1 + 0.5, 0.0, 1.0));
    if (f == 2.0) return clamp(vec3(l * 1.07 + 0.05, l * 0.94 + 0.02, l * 0.72), 0.0, 1.0) * mix(0.85, 1.0, vig);
    if (f == 3.0) {
        vec2 px = 1.0 / vec2(textureSize(img, 0));
        float lx = dot(textureLod(img, t + vec2(px.x, 0.0), 0.0).rgb - textureLod(img, t - vec2(px.x, 0.0), 0.0).rgb, vec3(0.333));
        float ly = dot(textureLod(img, t + vec2(0.0, px.y), 0.0).rgb - textureLod(img, t - vec2(0.0, px.y), 0.0).rgb, vec3(0.333));
        float edge = smoothstep(0.08, 0.22, length(vec2(lx, ly)));
        vec3 q = floor(clamp(mix(vec3(l), c, 1.5), 0.0, 1.0) * 4.0 + 0.5) / 4.0;
        vec2 cell = fract(gl_FragCoord.xy / 6.0) - 0.5;
        // (step() is hidden by the uniform of that name)
        float dots = (length(cell) <= 0.35 * (1.0 - l) && l <= 0.55) ? 1.0 : 0.0;
        return q * (1.0 - 0.25 * dots) * (1.0 - edge);
    }
    if (f == 4.0) {
        vec3 v = mix(vec3(l), c, 0.55) * vec3(1.08, 1.0, 0.84) + vec3(0.04, 0.03, 0.0);
        float grain = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
        return clamp(v * mix(0.7, 1.0, vig) + grain * 0.05, 0.0, 1.0);
    }
    if (f == 5.0) return vec3(smoothstep(0.12, 0.85, l) * mix(0.55, 1.0, vig));
    if (f == 6.0) return clamp((mix(vec3(l), c, 1.45) - 0.5) * 1.12 + 0.5, 0.0, 1.0);
    return c;
}
// the CRT filter's curved glass (strong): the picture bulges out, its edges and corners bent in
vec2 curve(vec2 u) {
    vec2 c = u * 2.0 - 1.0;
    c *= 1.0 + vec2(0.030, 0.042) * (c.yx * c.yx);
    return c * 0.5 + 0.5;
}
// the CRT filter: the glow of bright parts, the beam's scanlines (thinner on bright lines, as a beam spreads), an
// aperture grille's red, green and blue stripes one screen pixel each, the tube's darker edges; brightened back for
// what the grille and the scanlines take away
vec3 crtLook(vec3 c, vec2 t, vec2 u) {
    bool strong = crt.x == 2.0;
    vec2 px = 1.0 / vec2(textureSize(img, 0));
    vec3 g = textureLod(img, t + px * vec2(1.5, 0.5), 0.0).rgb + textureLod(img, t + px * vec2(-1.5, -0.5), 0.0).rgb +
             textureLod(img, t + px * vec2(0.5, -1.5), 0.0).rgb + textureLod(img, t + px * vec2(-0.5, 1.5), 0.0).rgb;
    g *= 0.25;
    c += g * g * (strong ? 0.22 : 0.12);
    float luma = dot(c, vec3(0.299, 0.587, 0.114));
    float ph = fract(gl_FragCoord.y / step.z), band = 1.0 - abs(ph * 2.0 - 1.0);
    float scan = 1.0 - (strong ? 0.50 : 0.28) * band * band * (1.0 - 0.45 * clamp(luma, 0.0, 1.0));
    int col = int(gl_FragCoord.x) % 3;
    float m = strong ? 0.68 : 0.84;
    vec3 grille = col == 0 ? vec3(1.0, m, m) : col == 1 ? vec3(m, 1.0, m) : vec3(m, m, 1.0);
    vec2 e = u * 2.0 - 1.0;
    float shade = 1.0 - (strong ? 0.32 : 0.18) * smoothstep(0.5, 1.5, length(e * vec2(0.92, 1.0)));
    return clamp(c * scan * grille * shade * (strong ? 1.42 : 1.18), 0.0, 1.0);
}
// the CRT television's screen (the TV sides): the tube's rounded corners in the dark bezel, its edges darker, the
// scanlines (one dark band every z pixels, a whole number so they stay even) and a faint glare on the glass; with
// the CRT filter on, its darker edges and scanlines are left to it
// opts.w 1: the 70s set's round-cornered, bulging tube; 2: the 2000s set's flat-faced one, squarer and evener
vec3 tube(vec3 c) {
    bool flat2000 = opts.w == 2.0;
    vec2 size = 1.0 / step.xy, p = uv * size;
    float r = size.y * (flat2000 ? 0.018 : 0.045);
    vec2 q = abs(p - size * 0.5) - (size * 0.5 - r);
    float corner = length(max(q, 0.0)) - r;
    vec2 e = uv * 2.0 - 1.0;
    float shade = 1.0 - (flat2000 ? 0.14 : 0.30) * smoothstep(0.45, 1.45, length(e * vec2(0.92, 1.0)));
    float phase = fract(gl_FragCoord.y / step.z);
    float scan = 1.0 - (flat2000 ? 0.10 : 0.16) * smoothstep(0.55, 1.0, 1.0 - abs(phase * 2.0 - 1.0));
    if (crt.x > 0.0) shade = scan = 1.0;
    float glare = flat2000 ? 0.03 * (1.0 - smoothstep(0.0, 0.25, abs(uv.y - 0.93))) * smoothstep(0.1, 0.5, uv.x)
                           : 0.045 * (1.0 - smoothstep(0.0, 0.9, length((uv - vec2(0.22, 0.86)) * vec2(1.0, 1.6))));
    c = c * shade * scan * (flat2000 ? 1.04 : 1.07) + glare;
    return mix(c, flat2000 ? vec3(0.015) : vec3(0.025, 0.022, 0.02), smoothstep(-1.0, 1.0, corner));
}
vec4 bicubic(vec2 uv) {
    vec2 size = vec2(textureSize(img, 0)), p = uv * size - 0.5, f = fract(p), c = floor(p) + 0.5;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    vec2 a = (c - 1.0) / size, b = (c + w2 / w12) / size, d = (c + 2.0) / size;
    vec4 r = (textureLod(img, vec2(a.x, a.y), 0.0) * w0.x + textureLod(img, vec2(b.x, a.y), 0.0) * w12.x + textureLod(img, vec2(d.x, a.y), 0.0) * w3.x) * w0.y;
    r += (textureLod(img, vec2(a.x, b.y), 0.0) * w0.x + textureLod(img, vec2(b.x, b.y), 0.0) * w12.x + textureLod(img, vec2(d.x, b.y), 0.0) * w3.x) * w12.y;
    r += (textureLod(img, vec2(a.x, d.y), 0.0) * w0.x + textureLod(img, vec2(b.x, d.y), 0.0) * w12.x + textureLod(img, vec2(d.x, d.y), 0.0) * w3.x) * w3.y;
    return clamp(r, 0.0, 1.0);
}
void main() {
    vec2 u = crt.x == 2.0 ? curve(uv) : uv;
    vec2 t = vec2(u.x, 1.0 - u.y), px = step.xy;
    // letterboxed: the picture in the middle band of the tube, black above and below
    float inside = 1.0;
    if (crt.z > 0.0) {
        float y = (u.y - 0.5) / crt.z + 0.5;
        inside = (y >= 0.0 && y <= 1.0) ? 1.0 : 0.0;
        t.y = 1.0 - clamp(y, 0.0, 1.0);
        px.y /= crt.z;
    }
    vec4 c;
    if (opts.y == 2.0) {
        c = bicubic(t);
    } else if (opts.y == 1.0) {
        int n = int(opts.z);
        c = vec4(0.0);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) c += textureLod(img, t + px * ((vec2(x, y) + 0.5) / float(n) - 0.5), 0.0);
        c /= float(n * n);
    } else {
        c = textureLod(img, t, 0.0);
    }
    c.rgb *= inside;
    // the gamma ramp's entry for each channel's 8 bit value, read exactly (sampled at 1.0 the ramp would wrap)
    if (opts.x > 0.0) {
        ivec3 i = clamp(ivec3(c.rgb * 255.0 + 0.5), ivec3(0), ivec3(255));
        c.rgb = vec3(texelFetch(lut, ivec2(i.r, 0), 0).r, texelFetch(lut, ivec2(i.g, 0), 0).g, texelFetch(lut, ivec2(i.b, 0), 0).b);
    }
    if (crt.y > 0.0) c.rgb = photoFilter(c.rgb, t, u);
    if (crt.x > 0.0) {
        c.rgb = crtLook(c.rgb, t, u);
        // past the curved glass's edge: the dark bezel
        vec2 out2 = max(-u, u - 1.0) / step.xy;
        c.rgb *= 1.0 - smoothstep(-0.5, 0.5, max(out2.x, out2.y));
    }
    if (opts.w > 0.0) c.rgb = tube(c.rgb);
    o = vec4(c.rgb, 1.0);
}
)";
// a 4:3 picture's sides, over the whole screen before the picture goes in the middle: the picture zoomed to the
// screen's width, blurred (a small mip level, nine taps) and dimmed; or a spider web drawn here, a corner each side
const char* kSidesFragment = R"(#version 430 core
in vec2 uv;
layout(binding = 0) uniform sampler2D img;
layout(binding = 1) uniform sampler2D lut;
uniform vec4 opts;  // x 1 blur, 2 web, 3 the web in the suit's colours, 4 a 70s CRT television, 5 a 2000s one,
                    // 6 comic book pages, 7 the city's skyline at night, 8 newspaper pages, 9 the game's interface;
                    // y the blur's mip level;
                    // z the screen's aspect over the picture's; w gamma
uniform vec4 screen;  // xy the screen in pixels
layout(location = 0) out vec4 o;
float line(float d, float width) { return 1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, abs(d)); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float fbm(vec2 p) { return 0.5 * noise(p) + 0.25 * noise(p * 2.03) + 0.125 * noise(p * 4.11) + 0.0625 * noise(p * 8.07); }
// inside a rounded box (centre c, half size h, radius r): 1 inside, 0 outside, a pixel's soft edge
float box(vec2 p, vec2 c, vec2 h, float r) {
    vec2 q = abs(p - c) - (h - r);
    return 1.0 - smoothstep(-0.5, 0.5, length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r);
}
// a round control knob at c, radius r: ridged dark plastic, a bright pointer at angle a (from straight up)
vec3 knob(vec3 c, vec2 p, vec2 at, float r, float a, float s) {
    vec2 d = p - at;
    float dist = length(d), ang = atan(d.x, -d.y);
    // its shadow on the panel, the tick marks around it
    c *= 1.0 - 0.45 * (1.0 - smoothstep(r, r + 7.0 * s, length(d - vec2(2.5, 3.5) * s)));
    float ring = step(r + 4.0 * s, dist) * step(dist, r + 9.0 * s);
    float onTick = abs(fract(ang / 6.2831853 * 12.0) - 0.5) * 2.0;  // 1 on one of the 12 ticks
    c = mix(c, vec3(0.12, 0.11, 0.10), ring * smoothstep(0.72, 0.9, onTick) * 0.9);
    float inside = 1.0 - smoothstep(r - 0.75, r + 0.75, dist);
    float ridges = 0.5 + 0.5 * sin(ang * 28.0);
    vec3 k = mix(vec3(0.07, 0.065, 0.06), vec3(0.16, 0.15, 0.14), ridges * smoothstep(r * 0.72, r * 0.8, dist));
    k += 0.10 * (1.0 - smoothstep(0.0, r, length(d + vec2(0.35, 0.4) * r)));  // light from the top left
    float cap = 1.0 - smoothstep(r * 0.70 - 0.75, r * 0.70 + 0.75, dist);
    k = mix(k, vec3(0.20, 0.19, 0.18) + 0.08 * (1.0 - smoothstep(0.0, r * 0.7, length(d + vec2(0.25, 0.3) * r))), cap);
    vec2 dir = vec2(sin(a), -cos(a));
    float along = dot(d, dir), across = abs(d.x * dir.y - d.y * dir.x);
    float pointer = step(r * 0.15, along) * step(along, r * 0.66) * (1.0 - smoothstep(1.2 * s, 2.2 * s, across));
    k = mix(k, vec3(0.86, 0.84, 0.78), pointer);
    return mix(c, k, inside);
}
// an old CRT television around the picture: a walnut cabinet, the dark bezel round the tube, the speaker's cloth on
// the left, the controls on the right (channel and volume knobs, the power button and its light, the speaker's slots)
vec3 television(vec2 p) {
    float s = screen.y / 720.0, bar = (screen.x - screen.x / opts.z) * 0.5;
    bool left = p.x < screen.x * 0.5;
    float x = left ? bar - p.x : p.x - (screen.x - bar);  // from the picture's edge outwards
    float w = bar;
    // walnut: grain along the cabinet, darker rings, a varnish's sheen from the top
    vec2 g = vec2(p.x * 0.012, p.y * 0.0021) / s;
    float grain = fbm(vec2(g.x * 3.0 + fbm(g * 3.0) * 2.5, g.y * 38.0));
    float rings = 0.5 + 0.5 * sin((g.x * 9.0 + fbm(g * 2.0 + 7.0) * 6.0) * 6.2831853);
    vec3 wood = mix(vec3(0.20, 0.105, 0.05), vec3(0.42, 0.24, 0.12), grain);
    wood *= 0.82 + 0.18 * rings;
    wood *= 0.9 + 0.22 * (1.0 - p.y / screen.y);
    vec3 c = wood;
    // the bezel round the tube: dark, a bevel lit on its outer edge
    float bez = 18.0 * s;
    if (x < bez) {
        c = vec3(0.045, 0.04, 0.038) + 0.05 * smoothstep(bez - 3.0 * s, bez, x);
    } else {
        c *= 1.0 - 0.5 * (1.0 - smoothstep(bez, bez + 10.0 * s, x));  // the bezel's shadow on the wood
    }
    // the cabinet's outer edge, rounded
    c *= 0.65 + 0.35 * smoothstep(0.0, 14.0 * s, w - x);
    vec2 lp = vec2(x, p.y);
    float pw = w - bez - 30.0 * s, cx = bez + 12.0 * s + pw * 0.5;
    if (left) {
        // the speaker: woven cloth in a frame
        float top = screen.y * 0.10, bottom = screen.y * 0.90;
        float in_frame = box(lp, vec2(cx, screen.y * 0.5), vec2(pw * 0.5 + 6.0 * s, (bottom - top) * 0.5 + 6.0 * s), 10.0 * s);
        float in_cloth = box(lp, vec2(cx, screen.y * 0.5), vec2(pw * 0.5, (bottom - top) * 0.5), 7.0 * s);
        c = mix(c, vec3(0.10, 0.06, 0.035), in_frame);
        vec2 t = lp / (2.2 * s);
        float weave = 0.5 + 0.25 * sin(t.x * 3.1415927) * sin(t.y * 3.1415927) + 0.25 * sin((t.x + t.y) * 1.5707963);
        vec3 cloth = mix(vec3(0.16, 0.12, 0.08), vec3(0.30, 0.24, 0.16), weave) * (0.85 + 0.3 * fbm(lp * 0.05 / s));
        cloth *= 1.0 - 0.35 * smoothstep(0.0, screen.y * 0.4, abs(p.y - screen.y * 0.45));
        c = mix(c, cloth, in_cloth);
    } else {
        // the control panel: brushed metal
        float top = screen.y * 0.08, bottom = screen.y * 0.92;
        vec2 pc = vec2(cx, (top + bottom) * 0.5), ph = vec2(pw * 0.5, (bottom - top) * 0.5);
        float shadow = box(lp - vec2(3.0, 4.0) * s, pc, ph, 9.0 * s);
        c *= 1.0 - 0.4 * shadow;
        float in_panel = box(lp, pc, ph, 9.0 * s);
        vec3 metal = vec3(0.56, 0.55, 0.52) * (0.86 + 0.14 * fbm(vec2(lp.x * 0.6 / s, lp.y * 0.02 / s)));
        metal *= 1.05 - 0.25 * (lp.y - top) / (bottom - top);
        metal = mix(metal, vec3(0.75, 0.74, 0.70), (1.0 - smoothstep(0.0, 2.0 * s, abs(lp.x - (cx - ph.x) - 1.0 * s))) * 0.6);
        c = mix(c, metal, in_panel);
        float kr = min(pw * 0.34, 34.0 * s);
        c = knob(c, lp, vec2(cx, screen.y * 0.22), kr, 0.9, s);   // the channel
        c = knob(c, lp, vec2(cx, screen.y * 0.43), kr * 0.82, -0.6, s);  // the volume
        // the power button and its red light
        vec2 bc = vec2(cx - pw * 0.12, screen.y * 0.565);
        c = mix(c, vec3(0.08, 0.075, 0.07), box(lp, bc, vec2(pw * 0.2, 9.0 * s), 4.0 * s));
        c = mix(c, vec3(0.20, 0.19, 0.18), box(lp, bc - vec2(0.0, 1.5) * s, vec2(pw * 0.2 - 2.0 * s, 6.0 * s), 3.0 * s));
        vec2 lc = vec2(cx + pw * 0.28, screen.y * 0.565);
        float led = length(lp - lc);
        c += vec3(1.0, 0.12, 0.08) * (1.0 - smoothstep(3.0 * s, 4.5 * s, led)) + vec3(0.6, 0.05, 0.03) * (1.0 - smoothstep(3.0 * s, 14.0 * s, led)) * 0.5;
        // the speaker's slots
        float st = screen.y * 0.64, sb = screen.y * 0.88;
        float slots = step(st, p.y) * step(p.y, sb) * line(mod(p.y - st, 11.0 * s) - 5.5 * s, 4.0 * s);
        c = mix(c, vec3(0.06, 0.055, 0.05), slots * box(lp, vec2(cx, (st + sb) * 0.5), vec2(pw * 0.38, (sb - st) * 0.5), 3.0 * s));
    }
    return c;
}
// the holes of a speaker grille: a staggered grid, d apart, each r across; 1 in a hole
float holes(vec2 p, float d, float r) {
    vec2 q = p / d;
    q.x += 0.5 * mod(floor(q.y), 2.0);
    return 1.0 - smoothstep(r - 0.6, r + 0.6, length(fract(q) - 0.5) * d);
}
// a 2000s CRT television around the picture: silver plastic, the glossy black bezel round a flat-faced tube, a
// stereo speaker's grille on each side, and on the right the front panel: power button with its green light, the
// channel and volume buttons, the yellow, white and red A/V inputs a console plugged into
vec3 television2000(vec2 p) {
    float s = screen.y / 720.0, bar = (screen.x - screen.x / opts.z) * 0.5;
    bool left = p.x < screen.x * 0.5;
    float x = left ? bar - p.x : p.x - (screen.x - bar);  // from the picture's edge outwards
    float w = bar, yn = p.y / screen.y;
    vec2 lp = vec2(x, p.y);
    // silver plastic, lit from above, a fine grain, a highlight where the cabinet's front turns
    vec3 c = mix(vec3(0.70, 0.71, 0.74), vec3(0.44, 0.45, 0.48), smoothstep(0.0, 1.0, yn));
    c *= 0.97 + 0.03 * noise(p * 0.9 / s);
    c += 0.07 * (1.0 - smoothstep(0.0, 10.0 * s, abs(x - (w - 20.0 * s))));
    c *= 0.72 + 0.28 * smoothstep(0.0, 12.0 * s, w - x);  // the edge curving away
    // the bezel: glossy black, its inner edge catching the light, a thin bright trim, its shadow on the silver
    float bez = 15.0 * s;
    if (x < bez) {
        c = vec3(0.025) + 0.05 * smoothstep(0.0, 3.0 * s, x) * (1.0 - smoothstep(4.0 * s, 9.0 * s, x)) +
            0.04 * (1.0 - yn);
    } else {
        c *= 1.0 - 0.35 * (1.0 - smoothstep(bez + 1.5 * s, bez + 10.0 * s, x));
        c = mix(c, vec3(0.88, 0.89, 0.91), 1.0 - smoothstep(0.5 * s, 1.5 * s, abs(x - bez - 1.0 * s)));
    }
    float gx0 = bez + 16.0 * s, gx1 = w - 26.0 * s, cx = (gx0 + gx1) * 0.5, hw = (gx1 - gx0) * 0.5;
    // the speaker: a dark, perforated grille in a recess
    float top = screen.y * 0.10, bottom = screen.y * (left ? 0.90 : 0.56);
    vec2 gc = vec2(cx, (top + bottom) * 0.5), gh = vec2(hw, (bottom - top) * 0.5);
    float recess = box(lp, gc, gh + 3.0 * s, 10.0 * s);
    c = mix(c, c * 0.62, recess);
    float grille = box(lp, gc, gh, 8.0 * s);
    vec3 metal = vec3(0.24, 0.25, 0.27) * (1.05 - 0.25 * (lp.y - top) / (bottom - top));
    metal = mix(metal, vec3(0.04, 0.04, 0.05), holes(lp - gc, 6.0 * s, 1.7 * s));
    c = mix(c, metal, grille);
    if (!left) {
        // the power button, round, and its green light
        vec2 pc = vec2(cx - hw * 0.25, screen.y * 0.645);
        float pr = 11.0 * s, pd = length(lp - pc);
        c *= 1.0 - 0.4 * (1.0 - smoothstep(pr, pr + 5.0 * s, length(lp - pc - vec2(1.5, 2.5) * s)));
        vec3 btn = vec3(0.55, 0.56, 0.59) + 0.18 * (1.0 - smoothstep(0.0, pr, length(lp - pc + vec2(3.0, 4.0) * s)));
        c = mix(c, btn, 1.0 - smoothstep(pr - 0.75, pr + 0.75, pd));
        c = mix(c, vec3(0.30, 0.31, 0.33), (1.0 - smoothstep(0.5, 1.5, abs(pd - pr * 0.45))) * 0.8);  // the power mark's ring
        vec2 lc = vec2(cx + hw * 0.55, screen.y * 0.645);
        float led = length(lp - lc);
        c = mix(c, vec3(0.15, 1.0, 0.35), 1.0 - smoothstep(2.5 * s, 3.5 * s, led));
        c += vec3(0.05, 0.45, 0.12) * (1.0 - smoothstep(3.0 * s, 12.0 * s, led)) * 0.6;
        // channel and volume: four small buttons
        for (int i = 0; i < 4; i++) {
            vec2 bc = vec2(cx + (float(i % 2) - 0.5) * hw * 1.0, screen.y * (0.725 + 0.045 * float(i / 2)));
            vec2 bh = vec2(hw * 0.38, 7.0 * s);
            c = mix(c, c * 0.6, box(lp - vec2(1.0, 2.0) * s, bc, bh, 4.0 * s) * 0.6);
            c = mix(c, vec3(0.50, 0.51, 0.54) + 0.06 * (1.0 - (lp.y - bc.y + bh.y) / (2.0 * bh.y)), box(lp, bc, bh, 4.0 * s));
        }
        // the A/V inputs: yellow (video), white and red (sound), in a dark strip
        float jy = screen.y * 0.86;
        c = mix(c, vec3(0.10, 0.10, 0.11), box(lp, vec2(cx, jy), vec2(hw, 13.0 * s), 6.0 * s));
        for (int i = 0; i < 3; i++) {
            vec2 jc = vec2(cx + (float(i) - 1.0) * hw * 0.62, jy);
            float jd = length(lp - jc), jr = 7.5 * s;
            vec3 ring = i == 0 ? vec3(0.95, 0.78, 0.10) : i == 1 ? vec3(0.92, 0.92, 0.90) : vec3(0.80, 0.10, 0.10);
            c = mix(c, ring * (0.85 + 0.25 * (1.0 - smoothstep(0.0, jr, length(lp - jc + vec2(2.0, 2.0) * s)))),
                    1.0 - smoothstep(jr - 0.75, jr + 0.75, jd));
            c = mix(c, vec3(0.75, 0.74, 0.70), 1.0 - smoothstep(jr * 0.5 - 0.75, jr * 0.5 + 0.75, jd));  // the metal sleeve
            c = mix(c, vec3(0.02), 1.0 - smoothstep(jr * 0.26 - 0.75, jr * 0.26 + 0.75, jd));
        }
    }
    return c;
}
// --- 0.5.0's decorations: each side its own composition, nothing of the web or the televisions ---
// p in pixels from the top left; the sides are screen.x / opts.z apart
float sideWidth() { return (screen.x - screen.x / opts.z) * 0.5; }
// rotated by a (radians) about c
vec2 rot(vec2 p, vec2 c, float a) {
    vec2 d = p - c;
    return c + vec2(d.x * cos(a) - d.y * sin(a), d.x * sin(a) + d.y * cos(a));
}
// a convex star of n points, outer radius r0, inner r1, at c: 1 inside
float star(vec2 p, vec2 c, float r0, float r1, float n, float a0) {
    vec2 d = p - c;
    float a = atan(d.y, d.x) - a0, seg = 6.2831853 / n;
    float f = abs(fract(a / seg) - 0.5) * 2.0;  // 0 at a point's tip, 1 between
    float r = mix(r0, r1, f);
    return 1.0 - smoothstep(r - 1.0, r + 1.0, length(d));
}
// comic book pages: panels in black ink on newsprint, flat printed colours with their halftone dots, speed lines, an
// impact burst, rooftops against a dotted sky; the panels laid out differently on each side
vec3 comic(vec2 p) {
    float s = screen.y / 720.0, w = sideWidth();
    bool left = p.x < screen.x * 0.5;
    vec2 q = vec2(left ? p.x : p.x - (screen.x - w), p.y);  // the side's own pixels
    vec3 paper = vec3(0.96, 0.93, 0.83) * (0.95 + 0.05 * noise(p * 0.35 / s));
    float m = 9.0 * s, g = 7.0 * s, ink = 3.2 * s;  // margin, gutter, the panels' border
    // the panels: their bottom edges (three or four a side), slanted a little as comic panels are
    float h = screen.y - 2.0 * m;
    vec4 cuts = left ? vec4(0.27, 0.52, 0.80, 2.0) : vec4(0.34, 0.63, 2.0, 2.0);
    float slant = (q.x / w - 0.5) * 22.0 * s * (left ? 1.0 : -1.0);
    float y = q.y - m + slant;
    int idx = 0;
    float top = 0.0, bottom = h;
    for (int i = 0; i < 3; i++) {
        float c = cuts[i] * h;
        if (c > h) break;
        if (y > c) { idx = i + 1; top = c + g; }
        else { bottom = min(bottom, c); break; }
    }
    if (idx < 3) bottom = min(bottom, (idx < 3 && cuts[idx] <= 1.0) ? cuts[idx] * h : h);
    vec2 pc = vec2(q.x - m, y - top);                 // in the panel
    vec2 ps = vec2(w - 2.0 * m, bottom - top);        // its size
    float inside = step(0.0, pc.x) * step(pc.x, ps.x) * step(0.0, pc.y) * step(pc.y, ps.y);
    if (inside < 0.5) return paper;
    float edge = min(min(pc.x, ps.x - pc.x), min(pc.y, ps.y - pc.y));
    // the halftone: a grid at 45 degrees, its dots growing with the shade
    vec2 hp = rot(p, vec2(0.0), 0.785398) / (5.0 * s);
    float hd = length(fract(hp) - 0.5);
    int kind = left ? idx : idx + 4;
    vec3 c = paper;
    vec2 u = pc / ps;  // 0..1 in the panel
    if (kind == 0 || kind == 6) {
        // speed lines from a point outside the panel, on a red tint
        vec2 o = vec2(kind == 0 ? 1.4 : -0.4, 0.45) * ps;
        float a = atan(pc.y - o.y, pc.x - o.x);
        float lines = smoothstep(0.55, 0.9, fract(a * 26.0 / 3.1415927 + noise(vec2(a * 40.0, 0.0)) * 0.6));
        float shade = 0.25 + 0.5 * u.y;
        c = mix(vec3(0.97, 0.84, 0.72), vec3(0.86, 0.16, 0.12), step(hd, 0.42 * shade));
        c = mix(c, vec3(0.08), lines * smoothstep(0.1, 0.6, length((pc - o) / ps.y)) * 0.85);
    } else if (kind == 1 || kind == 5) {
        // an impact: a yellow burst outlined in red, on cyan dots
        c = mix(vec3(0.93, 0.97, 0.98), vec3(0.15, 0.62, 0.86), step(hd, 0.36));
        vec2 bc = ps * vec2(0.5, 0.48);
        float r = min(ps.x, ps.y) * 0.46;
        float outer = star(pc, bc, r, r * 0.62, 11.0, 0.3), inner = star(pc, bc, r * 0.82, r * 0.5, 11.0, 0.3);
        c = mix(c, vec3(0.86, 0.12, 0.10), outer);
        c = mix(c, vec3(0.99, 0.85, 0.12), inner);
        c = mix(c, vec3(0.08), (outer - inner) * 0.0 + (1.0 - smoothstep(0.8, 1.6, abs(length(pc - bc) - r * 1.02))) * 0.0);
        // a lighter centre, printed in fewer dots
        c = mix(c, vec3(1.0, 0.97, 0.75), inner * (1.0 - smoothstep(0.0, r * 0.35, length(pc - bc))) * step(hd, 0.45));
    } else if (kind == 2 || kind == 4) {
        // rooftops and water towers against an evening sky of dots
        float sky = u.y;
        c = mix(vec3(0.99, 0.80, 0.30), vec3(0.84, 0.20, 0.28), step(hd, 0.18 + 0.32 * sky));
        c = mix(c, vec3(0.22, 0.18, 0.48), step(hd, 0.45) * smoothstep(0.55, 0.0, sky) * 0.85);
        float cell = floor(pc.x / (22.0 * s));
        float bh = ps.y * (0.42 + 0.33 * hash(vec2(cell, float(kind))));
        float roof = step(ps.y - bh, pc.y);
        // a water tower on some roofs: legs, a barrel, a cone
        vec2 tc = vec2((cell + 0.5) * 22.0 * s, ps.y - bh);
        float tower = step(0.55, hash(vec2(cell, 7.0))) *
                      max(box(pc, tc - vec2(0.0, 14.0 * s), vec2(6.0 * s, 7.0 * s), 1.5 * s),
                          step(abs(pc.x - tc.x), 7.0 * s - (tc.y - 26.0 * s - pc.y) * 0.9) * step(tc.y - 26.0 * s, pc.y) * step(pc.y, tc.y - 20.0 * s));
        c = mix(c, vec3(0.07, 0.06, 0.10), max(roof, tower));
        // lit windows on the near roofs
        vec2 wg = fract(pc / (vec2(6.0, 9.0) * s));
        float win = roof * step(ps.y - bh + 8.0 * s, pc.y) * step(0.35, wg.x) * step(0.4, wg.y) * step(0.6, hash(floor(pc / (vec2(6.0, 9.0) * s))));
        c = mix(c, vec3(0.99, 0.86, 0.30), win);
    } else {
        // a close-up's flat colours: a blue field with a white glint, the dots darker towards the bottom
        c = mix(vec3(0.20, 0.36, 0.85), vec3(0.08, 0.14, 0.45), step(hd, 0.2 + 0.35 * u.y));
        c = mix(c, vec3(0.97), (1.0 - smoothstep(0.0, 0.25, length((u - vec2(0.3, 0.3)) * vec2(1.0, 1.6)))) * 0.9);
    }
    // the ink border, with the paper's tooth
    float b = 1.0 - smoothstep(ink - 0.8, ink + 0.8, edge);
    return mix(c, vec3(0.05, 0.04, 0.05), b);
}
// the city at night: a sky from navy to the city's purple glow, stars, the moon on one side, three rows of buildings
// with lit windows, two searchlights, the river at the bottom with the lights' reflections
vec3 skyline(vec2 p) {
    float s = screen.y / 720.0, w = sideWidth();
    bool left = p.x < screen.x * 0.5;
    float yn = p.y / screen.y;
    vec3 c = mix(vec3(0.015, 0.02, 0.07), vec3(0.20, 0.07, 0.22), smoothstep(0.15, 0.78, yn));
    c = mix(c, vec3(0.45, 0.16, 0.18), smoothstep(0.62, 0.80, yn) * 0.6);
    // stars
    vec2 sc = floor(p / (3.0 * s));
    c += vec3(0.8, 0.85, 1.0) * step(0.9965, hash(sc)) * (1.0 - smoothstep(0.1, 0.55, yn)) * 0.9;
    // the moon, high on the left
    if (left) {
        vec2 mc = vec2(w * 0.42, screen.y * 0.12);
        float md = length(p - mc), mr = min(w * 0.18, 26.0 * s);
        c += vec3(0.35, 0.33, 0.45) * (1.0 - smoothstep(mr, mr * 4.0, md)) * 0.5;
        float disc = 1.0 - smoothstep(mr - 1.0, mr + 1.0, md);
        float shade = 0.85 + 0.15 * noise((p - mc) * 0.15 / s);
        c = mix(c, vec3(0.95, 0.93, 0.82) * shade, disc);
    }
    // searchlights from below, crossing
    for (int i = 0; i < 2; i++) {
        vec2 o = vec2((left ? 0.25 : 0.65) * w + float(i) * w * 0.3 + (left ? 0.0 : screen.x - w), screen.y * 0.86);
        float a = (i == 0 ? -0.28 : 0.22) * (left ? 1.0 : -1.0);
        vec2 dir = vec2(sin(a), -cos(a)), d = p - o;
        float along = dot(d, dir), across = abs(d.x * dir.y - d.y * dir.x);
        c += vec3(0.30, 0.32, 0.38) * step(0.0, along) * (1.0 - smoothstep(0.0, 6.0 * s + along * 0.09, across)) *
             (1.0 - smoothstep(0.0, screen.y * 0.8, along)) * 0.35;
    }
    // three rows of buildings, far to near
    float ground = screen.y * 0.86;
    for (int layer = 0; layer < 3; layer++) {
        float fl = float(layer);
        float cw = (14.0 + fl * 9.0) * s;  // a building's width
        float cell = floor((p.x + fl * 37.0) / cw);
        float hgt = screen.y * (0.18 + 0.10 * fl) * (0.45 + 1.1 * pow(hash(vec2(cell, fl * 3.1)), 1.8));
        float topy = ground - hgt;
        float lx = fract((p.x + fl * 37.0) / cw);
        // stepped tops and spires on the tall ones
        float tall = step(0.8, hash(vec2(cell, fl + 9.0)));
        float stepTop = topy - tall * step(0.3, lx) * step(lx, 0.7) * 10.0 * s - tall * step(0.47, lx) * step(lx, 0.53) * 26.0 * s;
        float inb = step(stepTop, p.y) * step(p.y, ground);
        vec3 col = layer == 0 ? vec3(0.11, 0.07, 0.17) : layer == 1 ? vec3(0.06, 0.045, 0.10) : vec3(0.025, 0.02, 0.04);
        if (inb > 0.5) {
            c = col;
            // windows: a grid, about a third lit, warm
            vec2 wc = vec2((p.x + fl * 37.0) / (4.0 * s + fl * 1.0 * s), (p.y - topy) / (6.0 * s + fl * 1.5 * s));
            vec2 wf = fract(wc);
            float lit = step(0.66 - fl * 0.06, hash(floor(wc) + vec2(cell * 13.0, fl)));
            float win = step(0.3, wf.x) * step(0.35, wf.y) * step(2.0 * s, p.y - topy) * step(0.12, lx) * step(lx, 0.88);
            c = mix(c, mix(vec3(0.95, 0.72, 0.35), vec3(0.75, 0.85, 1.0), step(0.85, hash(floor(wc) + 3.0))) * (0.55 + 0.25 * fl), win * lit);
            // a red light on a spire
            c += vec3(0.9, 0.1, 0.08) * tall * (1.0 - smoothstep(1.0 * s, 3.0 * s, length(vec2(lx - 0.5, 0.0) * cw + vec2(0.0, p.y - (topy - 26.0 * s)))));
        }
    }
    // the river: dark water, the lights drawn out in streaks
    if (p.y > ground) {
        float wy = (p.y - ground) / (screen.y - ground);
        vec3 water = mix(vec3(0.05, 0.04, 0.10), vec3(0.01, 0.01, 0.03), wy);
        float streak = step(0.75, hash(vec2(floor(p.x / (5.0 * s)), 1.0))) * (0.5 + 0.5 * sin(p.y * 0.9 / s + hash(vec2(floor(p.x / (5.0 * s)), 2.0)) * 6.0));
        water += vec3(0.55, 0.40, 0.20) * streak * (1.0 - wy) * 0.35;
        c = water;
    }
    // darker towards the picture
    float x = left ? w - p.x : p.x - (screen.x - w);
    return c * (0.55 + 0.45 * smoothstep(0.0, 30.0 * s, x));
}
// newspaper pages on a dark desk: newsprint, the masthead's black band, headlines, columns of type, a halftone
// photograph of rooftops, column rules; each page tilted a little, with its shadow
vec3 newspaper(vec2 p) {
    float s = screen.y / 720.0, w = sideWidth();
    bool left = p.x < screen.x * 0.5;
    vec2 q = vec2(left ? p.x : p.x - (screen.x - w), p.y);
    vec3 desk = vec3(0.10, 0.075, 0.06) * (0.8 + 0.4 * fbm(vec2(q.x * 0.01, q.y * 0.002) / s + (left ? 0.0 : 5.0)));
    float ang = left ? -0.035 : 0.03;
    vec2 pc = vec2(w * 0.5, screen.y * 0.5);
    vec2 r = rot(q, pc, ang);
    vec2 half_ = vec2(w * 0.5 - 8.0 * s, screen.y * 0.5 - 14.0 * s);
    float shadow = box(r + vec2(4.0, 6.0) * s, pc, half_, 2.0 * s);
    vec3 c = desk * (1.0 - 0.6 * shadow);
    float page = box(r, pc, half_, 1.5 * s);
    if (page < 0.01) return c;
    vec2 u = r - (pc - half_);  // from the page's top left
    vec2 sz = half_ * 2.0;
    vec3 paper = vec3(0.86, 0.84, 0.77) * (0.94 + 0.06 * noise(u * 0.4 / s)) * (0.96 + 0.04 * (u.y / sz.y));
    vec3 inkc = vec3(0.13, 0.12, 0.12);
    float m = 7.0 * s;
    vec3 pg = paper;
    float y = m;
    if (left) {
        // the masthead: a black band with a rule above and below
        pg = mix(pg, inkc, step(y, u.y) * step(u.y, y + 2.0 * s) * step(m, u.x) * step(u.x, sz.x - m));
        pg = mix(pg, inkc, step(y + 5.0 * s, u.y) * step(u.y, y + 30.0 * s) * step(m, u.x) * step(u.x, sz.x - m));
        pg = mix(pg, inkc, step(y + 33.0 * s, u.y) * step(u.y, y + 34.0 * s) * step(m, u.x) * step(u.x, sz.x - m));
        y += 44.0 * s;
    }
    // the headline: two bold lines
    for (int i = 0; i < 2; i++) {
        float lw = (sz.x - 2.0 * m) * (i == 0 ? 0.95 : 0.6);
        pg = mix(pg, inkc * 1.3, box(u, vec2(m + lw * 0.5, y + 6.0 * s), vec2(lw * 0.5, 6.0 * s), 1.5 * s));
        y += 17.0 * s;
    }
    y += 4.0 * s;
    // the photograph: rooftops in halftone
    float ph = left ? sz.y * 0.20 : sz.y * 0.30;
    vec2 pp = u - vec2(m, y);
    vec2 pz = vec2(sz.x - 2.0 * m, ph);
    if (pp.x > 0.0 && pp.y > 0.0 && pp.x < pz.x && pp.y < pz.y) {
        float cell = floor(pp.x / (12.0 * s));
        float bh = pz.y * (0.35 + 0.45 * hash(vec2(cell, left ? 1.0 : 2.0)));
        float shade = pp.y > pz.y - bh ? 0.75 : 0.25 + 0.3 * (pp.y / pz.y);
        vec2 hp = rot(u, vec2(0.0), 0.785398) / (3.2 * s);
        pg = mix(paper * 0.97, inkc, step(length(fract(hp) - 0.5), 0.5 * sqrt(shade)));
    }
    pg = mix(pg, inkc, (1.0 - smoothstep(0.4 * s, 1.0 * s, min(abs(pp.x), abs(pp.x - pz.x)))) * step(0.0, pp.y) * step(pp.y, pz.y));
    pg = mix(pg, inkc, (1.0 - smoothstep(0.4 * s, 1.0 * s, min(abs(pp.y), abs(pp.y - pz.y)))) * step(0.0, pp.x) * step(pp.x, pz.x));
    y += ph + 9.0 * s;
    // columns of type: two, with a rule between, lines of grey at a ragged end, a gap between paragraphs
    float colw = (sz.x - 2.0 * m - 6.0 * s) * 0.5;
    float lx = u.x - m;
    float col = lx < colw ? 0.0 : 1.0;
    float cx = lx - col * (colw + 6.0 * s);
    float ly = (u.y - y) / (6.0 * s);
    float line = floor(ly);
    float para = step(0.86, hash(vec2(line, col + (left ? 0.0 : 3.0))));
    float len = colw * (step(0.8, hash(vec2(line + 1.0, col))) > 0.5 ? 0.55 + 0.3 * hash(vec2(line, 9.0)) : 1.0);
    float type = step(0.0, ly) * step(u.y, sz.y - m) * step(0.0, cx) * step(cx, len) * step(0.35, fract(ly)) * step(fract(ly), 0.72) * (1.0 - para);
    // the type's texture: words
    type *= step(0.18, noise(vec2(cx / (2.3 * s), line * 7.0)));
    pg = mix(pg, inkc * 1.6, type * 0.85);
    pg = mix(pg, inkc, (1.0 - smoothstep(0.3 * s, 0.9 * s, abs(lx - colw - 3.0 * s))) * step(y, u.y) * step(u.y, sz.y - m));
    return mix(c, pg, page);
}
// the game's own interface: its menus' navy, steel bevels with cut corners, the yellow trim, diagonal light like its
// front end's, the screws at the frame's corners
vec3 interfaceFrame(vec2 p) {
    float s = screen.y / 720.0, w = sideWidth();
    bool left = p.x < screen.x * 0.5;
    vec2 q = vec2(left ? p.x : screen.x - p.x, p.y);  // mirrored: x from the screen's edge
    vec3 navy = vec3(0.157, 0.192, 0.275), dark = vec3(0.075, 0.098, 0.153), mid = vec3(0.388, 0.424, 0.506);
    vec3 light = vec3(0.612, 0.663, 0.776), yellow = vec3(0.90, 0.816, 0.247);
    vec3 c = mix(navy * 0.85, dark * 0.7, q.y / screen.y);
    // the front end's diagonal light
    float diag = fract((p.x * 0.8 + p.y) / (180.0 * s));
    c += vec3(0.18, 0.20, 0.26) * (smoothstep(0.0, 0.08, diag) - smoothstep(0.18, 0.3, diag)) * 0.35;
    // the frame: a panel inset from the edges, its corners cut at 45 degrees
    float inset = 12.0 * s, cut = 26.0 * s;
    vec2 a = vec2(inset, inset), b = vec2(w - inset * 0.6, screen.y - inset);
    vec2 d = min(q - a, b - q);  // distance inside, each way
    float corner = min(min(q.x - a.x + q.y - a.y, b.x - q.x + q.y - a.y), min(q.x - a.x + b.y - q.y, b.x - q.x + b.y - q.y)) - cut;
    float inside = min(min(d.x, d.y), corner * 0.7071);
    // the bevel: light on its outer edge, mid, then a dark groove
    vec3 frame = c;
    frame = mix(frame, light, (1.0 - smoothstep(0.0, 1.0, abs(inside - 1.0 * s))) * step(-1.0, inside));
    frame = mix(frame, mid, step(2.0 * s, inside) * step(inside, 6.0 * s));
    frame = mix(frame, dark * 0.6, step(6.0 * s, inside) * step(inside, 8.0 * s));
    vec3 panel = mix(navy, dark, smoothstep(0.0, screen.y, q.y)) * (0.92 + 0.08 * noise(q * 0.05 / s));
    // the panel's own lines: a lighter band near the top, thin rules
    panel = mix(panel, mid * 0.75, step(abs(q.y - screen.y * 0.18), 1.0 * s) * 0.6);
    panel = mix(panel, mid * 0.75, step(abs(q.y - screen.y * 0.82), 1.0 * s) * 0.6);
    frame = mix(frame, panel, step(8.0 * s, inside));
    c = mix(c, frame, step(0.0, inside));
    // the yellow trim along the cut corners
    float trim = (1.0 - smoothstep(0.5 * s, 1.5 * s, abs(corner + 9.0 * s))) * step(0.0, min(d.x, d.y));
    c = mix(c, yellow, trim * step(abs(q.y - screen.y * 0.5), screen.y * 0.5));
    // the screws: hexagons near the corners
    for (int i = 0; i < 2; i++) {
        vec2 sc = vec2(w * 0.5 - inset * 0.2, i == 0 ? inset + 34.0 * s : screen.y - inset - 34.0 * s);
        vec2 hd = abs(q - sc);
        float hex = max(hd.x * 0.866 + hd.y * 0.5, hd.y) - 5.0 * s;
        c = mix(c, mix(light, mid, step(0.0, q.y - sc.y)), 1.0 - smoothstep(-0.7, 0.7, hex));
        c = mix(c, dark, (1.0 - smoothstep(0.5 * s, 1.2 * s, abs(q.x - sc.x))) * step(hex, 0.0) * step(abs(q.y - sc.y), 3.5 * s));
    }
    // the picture's edge: a thin steel line, and a shadow
    float edge = w - q.x;
    c *= 0.7 + 0.3 * smoothstep(0.0, 10.0 * s, edge);
    c = mix(c, light, 1.0 - smoothstep(0.5 * s, 1.5 * s, edge));
    return c;
}
void main() {
    vec3 c;
    if (opts.x == 6.0) {
        c = comic(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 7.0) {
        c = skyline(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 8.0) {
        c = newspaper(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 9.0) {
        c = interfaceFrame(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 5.0) {
        c = television2000(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 4.0) {
        c = television(vec2(uv.x, 1.0 - uv.y) * screen.xy);
    } else if (opts.x == 1.0) {
        vec2 t = vec2(uv.x, 0.5 - (uv.y - 0.5) / opts.z);
        vec2 px = 1.5 / vec2(textureSize(img, int(opts.y)));
        c = vec3(0.0);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) c += textureLod(img, t + px * vec2(x, y), opts.y).rgb * ((x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0));
        c /= 16.0;
        if (opts.w > 0.0) {
            ivec3 i = clamp(ivec3(c * 255.0 + 0.5), ivec3(0), ivec3(255));
            c = vec3(texelFetch(lut, ivec2(i.r, 0), 0).r, texelFetch(lut, ivec2(i.g, 0), 0).g, texelFetch(lut, ivec2(i.b, 0), 0).b);
        }
        c *= 0.42;
    } else {
        // pixels from the top left; the web hangs from the screen's top corner on each side
        vec2 p = vec2(uv.x, 1.0 - uv.y) * screen.xy;
        bool left = p.x < screen.x * 0.5;
        vec2 d = left ? p : vec2(screen.x - p.x, p.y);
        float r = length(d) + 1e-3, a = atan(d.y, d.x);
        const float spokes = 9.0, k = 1.5707963 / spokes;
        float sa = a / k, fa = fract(sa);
        float spoke = r * sin(abs(fa - (fa > 0.5 ? 1.0 : 0.0)) * k);
        // rings further apart going out, sagging between the spokes
        float u = log(r / 26.0) / log(1.32), ring = 26.0 * pow(1.32, floor(u + 0.5));
        float sag = 1.0 - 0.09 * sin(3.1415927 * fa);
        float dr = r - ring * sag;
        if (opts.x == 3.0) {
            // the suit: red where the web is, a seam, blue beyond it, the webbing dark and raised (a lighter rim on
            // the side towards the corner), all a little darker towards the picture
            float bound = screen.y * (0.56 + 0.05 * sin(a * 2.6 + 0.4));
            float red = 1.0 - smoothstep(bound - 1.5, bound + 1.5, r);
            float thick = max(line(spoke, 2.2) * smoothstep(18.0, 50.0, r), line(dr, 2.0) * step(0.0, u));
            float rim = max(line(spoke - 1.6, 1.2) * smoothstep(18.0, 50.0, r), line(dr + 1.7, 1.1) * step(0.0, u));
            vec3 suit = mix(vec3(0.07, 0.12, 0.40), vec3(0.58, 0.05, 0.07), red);
            suit *= 1.0 - 0.28 * smoothstep(0.0, screen.y * 1.2, r) - 0.12 * (1.0 - uv.y) * (1.0 - red);
            suit = mix(suit, vec3(0.80, 0.22, 0.20), rim * red * 0.45);
            suit = mix(suit, vec3(0.035, 0.015, 0.02), thick * red);
            suit = mix(suit, vec3(0.02, 0.02, 0.03), line(r - bound, 3.0));  // the seam
            float bar = (screen.x - screen.x / opts.z) * 0.5;  // a side's width: the picture is screen.x / opts.z across
            suit *= mix(0.6, 1.0, smoothstep(0.0, 26.0, bar - d.x));
            c = suit;
        } else {
            float web = max(line(spoke, 1.3) * smoothstep(20.0, 60.0, r), line(dr, 1.1) * step(0.0, u));
            vec3 bg = mix(vec3(0.10, 0.015, 0.02), vec3(0.015, 0.03, 0.10), uv.y);
            bg *= 1.0 - 0.55 * smoothstep(0.0, screen.y * 1.1, r);
            c = mix(bg, vec3(0.62, 0.66, 0.74), web * 0.38 * (1.0 - smoothstep(screen.y * 0.4, screen.y * 1.3, r)));
        }
    }
    o = vec4(c, 1.0);
}
)";
// a depth buffer read as A8R8G8B8, as the console reads its D24S8 words: A Z[23:16], R Z[15:8], G Z[7:0], B the
// stencil (left 0: no effect here reads it). The city's depth effects look the depth up through a dependent read.
const char* kDepthColourFragment = R"(#version 430 core
layout(binding = 0) uniform sampler2D depth;
layout(location = 0) out vec4 o;
void main() {
    uint z = uint(clamp(texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r, 0.0, 1.0) * 16777215.0 + 0.5);
    o = vec4(float((z >> 8) & 255u), float(z & 255u), 0.0, float(z >> 16)) / 255.0;
}
)";
const char* kDepthFragment = R"(#version 430 core
in vec2 uv;
layout(binding = 0) uniform sampler2D img;
void main() { gl_FragDepth = texture(img, uv).r; }
)";

class GlBackend final : public Backend {
public:
    explicit GlBackend(Host* host) : host_(host) {}
    bool Init(uint32_t width, uint32_t height) override;
    void Clear(const State& s, uint32_t count, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t stencil) override;
    void Draw(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) override;
    void Copy(const Surface& src, const Surface& dst, uint32_t count, uint32_t src_rects, uint32_t dst_points) override;
    void Present(const Surface& front) override;
    void Sync(uint32_t data, uint32_t size) override;
    void SyncLate(uint32_t data) override { Sync(data, 0); }
    void Flush() override {
        Own();
        glFlush();
    }
    void SetGamma(const uint8_t* ramp) override {
        std::memcpy(ramp_, ramp, sizeof(ramp_));
        ramp_dirty_ = true;
    }
    void ClearReport() override { counted_.clear(); }
    void SetSwapInterval(uint32_t blanks) override {
        Own();
        blanks_ = blanks;
        host_->SetSwapInterval(blanks);
    }
    void GetReport(uint32_t report) override;

private:
    // targets
    uint64_t SizedTargetKey(uint32_t data, bool depth, uint32_t gw, uint32_t gh) const;
    Target* FindTarget(const Surface& s, bool depth);
    Target* EnsureTarget(const Surface& s, bool depth);
    bool TargetStale(uint32_t data) const;
    void UploadTarget(Target& t, const Surface& s);
    GLuint Framebuffer(const Target* rt, const Target* ds);
    bool BindTargets(const State& s);
    bool DepthCopy(const State& s);
    GLuint Feedback(Target& t);
    // the render scale and the way frames are shown, from the host at the start and after every frame
    void ApplyPicture();
    void Rescale(Target& t);
    // a colour texture at w x h and its framebuffer, for passes through the console's size
    GLuint Scratch(uint32_t w, uint32_t h);
    void PresentFrame(Target& t, uint32_t sw, uint32_t sh);
    // textures
    void BindTexture(const State& s, int stage, DrawTextures& st);
    void BindGuestTexture(const State& s, int stage, const TextureDesc& d, const FormatInfo& fi, DrawTextures& st);
    void LookAtMovieFrame(const TextureDesc& d);
    void CreateTexture(Tex& tx, const TextureDesc& d, const FormatInfo& fi);
    void UploadTexture(Tex& tx, const TextureDesc& d, const FormatInfo& fi, const uint32_t* colours);
    GLuint Sampler(const State& s, int i, const DrawTextures& st);
    // shaders and state
    GLuint Program(const State& s, const Assembled& a, const DrawShaders& sh, const PixelKey& pk);
    void ApplyState(const State& s, const Assembled& a);
    void UploadConstants(const State& s, const DrawShaders& sh, const DrawTextures& st, uint32_t gw, uint32_t gh);
    // the 16:9 picture's squeeze of the draw (squeeze_, squeeze_all_; ext.zw in the shaders)
    void Squeeze(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices, const DrawTextures& st,
                 uint64_t vkey);
    void DrawGeometry(const Assembled& a);
    void FullScreen(GLuint program);
    void Blit(GLuint tex, float gamma, bool alpha, bool flip);
    void ReleaseOldTextures();
    void LogPerf();
    // GLPROBE="frame x y": in that frame, every draw that changes the pixel (x, y) of a 640x480 target, logged
    void Probe(const State& s, const DrawTextures& st, const PixelKey& pk) {
        static long pf = -1, px = 0, py = 0;
        static bool init = false;
        if (!init) {
            init = true;
            if (const char* e = std::getenv("GLPROBE")) std::sscanf(e, "%ld %ld %ld", &pf, &px, &py);
        }
        if (long(frame_) != pf || !bound_rt_ || bound_rt_->gw != 640) return;
        static uint32_t last = 0, last_ds = 0;
        uint32_t v = 0, ds = 0;
        GLint hx = ScaledCoord(int(px), float(bound_rt_->w) / 640.0f), hy = ScaledCoord(int(py), float(bound_rt_->h) / float(bound_rt_->gh));
        glReadPixels(hx, hy, 1, 1, GL_BGRA, GL_UNSIGNED_BYTE, &v);
        if (bound_ds_) glReadPixels(hx, hy, 1, 1, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, &ds);
        static const bool all = std::getenv("GLPROBE_ALL") != nullptr;  // every draw, changed or not
        if (v == last && ds == last_ds && !all) return;
        last = v;
        last_ds = ds;
        std::string tex;
        for (int i = 0; i < 4; i++) {
            TextureDesc d;
            if (!s.textures[size_t(i)] || !Describe(s.textures[size_t(i)], d)) continue;
            char b[96];
            std::snprintf(b, sizeof b, " t%d=%08X:%ux%u/%X%s", i, d.data, d.width, d.height, d.format, st.rt[i] ? "(target)" : "");
            tex += b;
        }
        const Assembled& a = asm_;
        std::string el;
        for (int r = 0; r < 16; r++)
            if ((a.regs >> r) & 1) {
                char b[64];
                std::snprintf(b, sizeof b, " v%d:%u@%u/b%u/d%u", r, a.elements[size_t(r)].format, a.elements[size_t(r)].offset,
                              a.elements[size_t(r)].buffer, unsigned(a.decode >> (r * 4)) & 15);
                el += b;
            }
        LOGI("probe:   vertices%s, %u buffers (stride %u, %u bytes), %u indices%s, %u drawn, base %d, %u vertices", el.c_str(),
             a.buffer_count, a.buffer_count ? a.buffers[0].stride : 0, a.buffer_count ? a.buffers[0].bytes : 0, a.index_count,
             a.index_src == a.indices.data() ? " (rebuilt)" : "", a.draw_count, a.base_vertex, a.vertex_count);
        LOGI("probe: draw %llu rt %08X pixel %08X z %06X stencil %02X | vs %X prog %d ps %u modes %X combiners %u%s | z %u func %X write %u "
             "bias %u, blend %u %X %X",
             (unsigned long long)frame_draws_, bound_rt_->data, v, ds >> 8, ds & 0xFF, s.vs_handle, (s.vs_handle & 1) && s.vs && !s.vs->program.empty(), pk.programmable, pk.tex_modes,
             pk.count, tex.c_str(), s.rs[kRsZEnable], SimpleState(s, kMZFunc), SimpleState(s, kMZWriteEnable),
             SimpleState(s, kMSolidOffsetEnable), SimpleState(s, kMBlendEnable), SimpleState(s, kMSrcBlend), SimpleState(s, kMDestBlend));
    }
    // the context on the calling thread
    void Own() {
        std::thread::id me = std::this_thread::get_id();
        if (owner_ == me) return;
        if (!host_->MakeCurrent()) LOG_FIRST(4, "gl: the context did not move to this thread");
        owner_ = me;
    }

    Host* host_;
    std::thread::id owner_;
    Picture pic_;
    float sx_ = 1, sy_ = 1;  // host pixels per console pixel across and down, the frame's targets
    // a target's host size: the render scale only for targets at least half the frame each way (the frame, its depth,
    // copies of it); smaller ones (shadow maps, reflections, glow passes) stay at the console's size, as their
    // pixels hardly show and their cost would grow with the scale
    bool Upscaled(uint32_t gw, uint32_t gh) const { return gw * 2 >= guest_w_ && gh * 2 >= guest_h_; }
    uint32_t HostW(uint32_t gw, uint32_t gh) const { return Upscaled(gw, gh) ? ScaledSize(gw, sx_) : gw; }
    uint32_t HostH(uint32_t gw, uint32_t gh) const { return Upscaled(gw, gh) ? ScaledSize(gh, sy_) : gh; }
    float squeeze_ = 0, squeeze_all_ = 0;
    // the 16:9 picture's small draws found in perspective (not flat), by the program, layout, buffers and range drawn,
    // with the frame they last were: a 3D draw (sparks, debris, a sign) stays one, and is not transformed on the CPU
    // again for a while
    std::unordered_map<uint64_t, uint64_t> not_flat_;
    GLint max_texture_ = 0;  // GL_MAX_TEXTURE_SIZE
    uint32_t max_aniso_ = 1;  // what the driver takes, 1 without anisotropic filtering  // the draw's: what is drawn flat narrowed this much, all of it or not at the edges
    GLuint scratch_tex_ = 0, scratch_fbo_ = 0;
    uint32_t scratch_w_ = 0, scratch_h_ = 0;
    // the present: programs, and the frame with mipmaps for blurred sides
    GLuint present_ = 0, sides_ = 0, sides_tex_ = 0;
    // the GPU's time a frame: a timer query from one swap to the next, read a few frames later (never waited for)
    static constexpr int kGpuQueries = 4;
    GLuint gpu_q_[kGpuQueries] = {};
    bool gpu_q_live_[kGpuQueries] = {};
    int gpu_q_at_ = -1;
    void GpuTimer();
    GLuint present_crt_prog_ = 0;
    GLint present_opts_ = -1, present_step_ = -1, sides_opts_ = -1, sides_screen_ = -1;
    GLint crt_opts_ = -1, crt_step_ = -1, crt_crt_ = -1;
    uint32_t sides_w_ = 0, sides_h_ = 0;
    GLuint web_tex_ = 0, web_fbo_ = 0;  // the web sides, drawn once for the screen's size
    uint32_t web_w_ = 0, web_h_ = 0;
    float web_mode_ = 0;  // 2 the web, 3 in the suit's colours
    bool raw_probe_ = false;  // GLPROBE_RAW's draw
    uint32_t guest_w_ = 640, guest_h_ = 480;
    std::unordered_map<uint64_t, Target> targets_;
    std::unordered_map<uint32_t, uint64_t> target_used_;
    std::map<std::pair<GLuint, GLuint>, GLuint> fbos_;
    std::unordered_map<uint64_t, Tex> textures_;
    // The game's movies in its 16:9 picture. The cutscenes are letterboxed for the cinema, black bands across the top
    // and bottom of their 4:3 frame: they fill the screen's width, enlarged by 4/3 with their bands cut to fit. Those
    // with a picture up to their top or bottom (the logos, the attract demo) stay 4:3 in the middle. Each movie frame
    // texture is looked at as it changes; a movie whose texture isn't drawn for 2 seconds is judged afresh.
    struct MovieFit {
        uint64_t last = 0;     // the frame it was last drawn
        bool picture = false;  // a frame with something in its middle seen
        bool tall = false;     // a frame with something in the bands the width would cut: it stays 4:3
    };
    std::unordered_map<uint32_t, MovieFit> movies_;
    std::unordered_map<uint64_t, GLuint> samplers_;
    // shaders by their source's hash, programs by both hashes, and the draw keys that led to them
    std::unordered_map<uint64_t, GLuint> vshaders_, fshaders_;
    std::map<std::pair<uint64_t, uint64_t>, GLuint> by_source_;
    std::map<std::pair<uint64_t, uint64_t>, GLuint> programs_;
    ShaderList shader_list_;
    uint32_t blanks_ = 1;
    // the frame before: when it ended, and the counters then, for the hitch lines
    Clock::time_point frame_end_ = Clock::now();
    Perf frame_perf_;
    uint64_t hitches_logged_ = 0, total_warmed_ = 0;
    double frame_avg_ = 33.0;  // recent frames, ms
    void Warm(double budget_ms);
    void LogHitch(double frame_ms);
    Target* bound_rt_ = nullptr;
    Target* bound_ds_ = nullptr;
    GLuint vao_ = 0, white_ = 0, white_cube_ = 0, white_3d_ = 0, shadow_white_ = 0, lut_ = 0;
    GLuint blit_ = 0, depth_copy_ = 0, depth_colour_ = 0;
    GLuint DepthAsColour(Target& t);
    GLint blit_opts_ = -1;
    Ring vertices_, indices_, uniforms_;
    GLint ubo_align_ = 256;
    StateCache cache_;
    // the constants last put in the ring, drawn from again while they are the same
    std::array<std::array<float, 4>, 192> last_vsc_{};
    DrawConstants last_dc_{};
    size_t vsc_at_ = 0, dc_at_ = 0;
    uint64_t vsc_lap_ = ~0ull, dc_lap_ = ~0ull;
    Assembled asm_;
    std::vector<float> zero_vertices_;
    uint8_t ramp_[768] = {};
    bool ramp_dirty_ = false, gamma_ = false;
    uint64_t frame_ = 0;
    uint64_t frame_draws_ = 0;
    // visibility tests
    std::vector<std::pair<GLuint, float>> counted_;  // a query and the host pixels per console pixel it counted
    std::vector<GLuint> free_queries_;
    Perf perf_;
    Clock::time_point perf_t_ = Clock::now();
    uint64_t perf_frames_ = 0;
};

bool GlBackend::Init(uint32_t width, uint32_t height) {
    guest_w_ = width;
    guest_h_ = height;
    if (!host_->MakeCurrent()) return false;
    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    LOGI("gl: %s, %s, OpenGL %d.%d, guest %ux%u", reinterpret_cast<const char*>(glGetString(GL_VENDOR)),
         reinterpret_cast<const char*>(glGetString(GL_RENDERER)), major, minor, width, height);
    if (major * 10 + minor < 43) {
        LOGE("gl: OpenGL 4.3 is needed");
        return false;
    }
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &ubo_align_);
    // anisotropic filtering: core in 4.6, an extension before
    if (major * 10 + minor >= 46 || glapi::HasExtension("GL_EXT_texture_filter_anisotropic") ||
        glapi::HasExtension("GL_ARB_texture_filter_anisotropic")) {
        GLfloat most = 1;
        glGetFloatv(0x84FF, &most);  // GL_MAX_TEXTURE_MAX_ANISOTROPY
        max_aniso_ = uint32_t(std::max(1.0f, most));
    }
    LOGI("gl: anisotropic filtering up to %ux", max_aniso_);
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    bool persistent = glBufferStorage && (major * 10 + minor >= 44 || glapi::HasExtension("GL_ARB_buffer_storage"));
    LOGI("gl: %s buffers", persistent ? "persistently mapped" : "mapped per write");
    vertices_.Init(GL_ARRAY_BUFFER, 32u << 20, persistent);
    indices_.Init(GL_ELEMENT_ARRAY_BUFFER, 8u << 20, persistent);
    uniforms_.Init(GL_UNIFORM_BUFFER, 16u << 20, persistent);
    // stages without a texture read opaque white of their kind
    uint32_t white = 0xFFFFFFFF;
    auto plain = [&](GLuint& t, GLenum kind) {
        glGenTextures(1, &t);
        glBindTexture(kind, t);
        if (kind == GL_TEXTURE_CUBE_MAP) {
            for (int f = 0; f < 6; f++) glTexImage2D(GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f), 0, GL_RGBA8, 1, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, &white);
        } else if (kind == GL_TEXTURE_3D) {
            glTexImage3D(kind, 0, GL_RGBA8, 1, 1, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, &white);
        } else {
            glTexImage2D(kind, 0, GL_RGBA8, 1, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, &white);
        }
        glTexParameteri(kind, GL_TEXTURE_MAX_LEVEL, 0);
    };
    plain(white_, GL_TEXTURE_2D);
    plain(white_cube_, GL_TEXTURE_CUBE_MAP);
    plain(white_3d_, GL_TEXTURE_3D);
    glGenTextures(1, &shadow_white_);
    glBindTexture(GL_TEXTURE_2D, shadow_white_);
    float one = 1;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, 1, 1, 0, GL_DEPTH_COMPONENT, GL_FLOAT, &one);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    // gamma ramp
    glGenTextures(1, &lut_);
    glBindTexture(GL_TEXTURE_2D, lut_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    GLuint fsv = Compile(GL_VERTEX_SHADER, glsl::kFullScreenVertex);
    blit_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kBlitFragment));
    depth_copy_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kDepthFragment));
    depth_colour_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kDepthColourFragment));
    if (!blit_) return false;
    blit_opts_ = glGetUniformLocation(blit_, "opts");
    present_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kPresentFragment));
    present_crt_prog_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kPresentCrtFragment));
    sides_ = Link(fsv, Compile(GL_FRAGMENT_SHADER, kSidesFragment));
    if (!present_) return false;
    present_opts_ = glGetUniformLocation(present_, "opts");
    present_step_ = glGetUniformLocation(present_, "step");
    if (present_crt_prog_) {
        crt_opts_ = glGetUniformLocation(present_crt_prog_, "opts");
        crt_step_ = glGetUniformLocation(present_crt_prog_, "step");
        crt_crt_ = glGetUniformLocation(present_crt_prog_, "crt");
    }
    if (sides_) {
        sides_opts_ = glGetUniformLocation(sides_, "opts");
        sides_screen_ = glGetUniformLocation(sides_, "screen");
    }
    ApplyPicture();
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    // the list is the GLSL, the same whatever the driver: named by the shader generator's version only (it changes
    // only when the GLSL does, kShaderGenerator), so a new port version, or a port built with another Mesa, keeps it,
    // a list of an earlier generator updated (glsl::ListEdits). Lists before 0.3.1 were named by the driver too
    // ("sm2nx glsl list 1 <renderer>, <version>, shaders N", 0.2.0's "..., port 0.2.0", generator 2): kept whatever
    // their driver
    shader_list_.Open(
        host_->CachePath(), "sm2nx glsl list 2, shaders " + std::to_string(kShaderGenerator), kShaderGenerator,
        [](const std::string& line) {
            auto ends = [&](const char* tail) {
                size_t n = std::strlen(tail);
                return line.size() >= n && line.compare(line.size() - n, n, tail) == 0;
            };
            if (ends(", port 0.2.0")) return line.rfind("sm2nx glsl list 1 ", 0) == 0 ? 2 : 0;
            if (line.rfind("sm2nx glsl list 1 ", 0) != 0 && line.rfind("sm2nx glsl list 2, ", 0) != 0) return 0;
            size_t at = line.rfind(", shaders ");
            if (at == std::string::npos) return 0;
            int g = std::atoi(line.c_str() + at + 10);
            return g >= 2 && g <= kShaderGenerator ? g : 0;
        },
        [](int since) { return glsl::ListEdits(since); });
    // the first call from whichever thread draws takes the context
    glFinish();
    host_->Release();
    owner_ = std::thread::id();
    return true;
}

// targets_ key of a surface's colour or depth target; a smaller depth surface laid on the depth buffer's memory is a
// target of its own
uint64_t GlBackend::SizedTargetKey(uint32_t data, bool depth, uint32_t gw, uint32_t gh) const {
    uint64_t key = uint64_t(data) << 1 | (depth ? 1 : 0);
    if (!(depth && (gw != guest_w_ || gh != guest_h_))) return key;
    return key | uint64_t(gw) << 34 | uint64_t(gh) << 48;
}

Target* GlBackend::FindTarget(const Surface& s, bool depth) {
    if (!s.header) return nullptr;
    uint32_t data = mem::VirtualFromPhysical(s.data), gw, gh;
    SurfaceSize(s, gw, gh);
    auto it = targets_.find(SizedTargetKey(data, depth, gw, gh));
    if (it == targets_.end() || it->second.gw != gw || it->second.gh != gh) return nullptr;
    target_used_[data] = frame_;
    return &it->second;
}

Target* GlBackend::EnsureTarget(const Surface& s, bool depth) {
    if (!s.header) return nullptr;
    uint32_t data = mem::VirtualFromPhysical(s.data), gw, gh;
    SurfaceSize(s, gw, gh);
    uint64_t key = SizedTargetKey(data, depth, gw, gh);
    target_used_[data] = frame_;
    auto it = targets_.find(key);
    if (it != targets_.end() && it->second.gw == gw && it->second.gh == gh) return &it->second;
    if (it != targets_.end()) {  // resized: made again
        if (bound_rt_ == &it->second || bound_ds_ == &it->second) bound_rt_ = bound_ds_ = nullptr;
        for (auto f = fbos_.begin(); f != fbos_.end();) {
            if (f->first.first == it->second.tex || f->first.second == it->second.tex) {
                glDeleteFramebuffers(1, &f->second);
                f = fbos_.erase(f);
            } else {
                ++f;
            }
        }
        glDeleteTextures(1, &it->second.tex);
        if (it->second.fb) glDeleteTextures(1, &it->second.fb);
        targets_.erase(it);
    }
    Target t;
    t.depth = depth;
    t.gw = gw;
    t.gh = gh;
    t.w = HostW(gw, gh);
    t.h = HostH(gw, gh);
    t.data = data;
    if (std::getenv("GLTRACE")) LOGI("gl: frame %llu new %s target %08X %ux%u", (unsigned long long)frame_, depth ? "depth" : "colour", data, gw, gh);
    TextureDesc d;
    if (DescribeSurface(s, d)) {
        t.format = d.format;
        t.pitch = d.linear ? d.pitch : gw * (Format(d.format).bits / 8);
    }
    if (!t.pitch) t.pitch = (gw * 4 + 63) & ~63u;
    t.bytes = t.pitch * gh;
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    if (depth) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, GLsizei(t.w), GLsizei(t.h), 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
    } else {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(t.w), GLsizei(t.h), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    cache_.Forget();
    perf_.targets++;
    t.epoch = DirtyEpoch(data);
    t.sig = MemSig(data, t.bytes);
    Target& ref = targets_[key] = std::move(t);
    // a new target starts black, or at the far depth
    GLuint fbo = Framebuffer(depth ? nullptr : &ref, depth ? &ref : nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glDisable(GL_SCISSOR_TEST);
    if (depth) {
        glDepthMask(GL_TRUE);
        glStencilMask(0xFF);
        glClearDepth(1.0);
        glClearStencil(0);
        glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    } else {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    bound_rt_ = bound_ds_ = nullptr;
    return &ref;
}

GLuint GlBackend::Framebuffer(const Target* rt, const Target* ds) {
    std::pair<GLuint, GLuint> key{rt ? rt->tex : 0, ds ? ds->tex : 0};
    auto it = fbos_.find(key);
    if (it != fbos_.end()) return it->second;
    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (rt) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt->tex, 0);
    if (ds) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, ds->tex, 0);
    glDrawBuffer(rt ? GL_COLOR_ATTACHMENT0 : GL_NONE);
    glReadBuffer(rt ? GL_COLOR_ATTACHMENT0 : GL_NONE);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) LOG_FIRST(8, "gl: framebuffer incomplete (%X) for %ux%u", st, rt ? rt->gw : ds->gw, rt ? rt->gh : ds->gh);
    fbos_[key] = fbo;
    return fbo;
}

// long unused: the title freed it and other data is at this address now
bool GlBackend::TargetStale(uint32_t data) const {
    auto it = target_used_.find(data);
    uint64_t used = it == target_used_.end() ? 0 : it->second;
    return frame_ - used > kStaleFrames;
}

// CPU pixels of a colour surface into its target
void GlBackend::UploadTarget(Target& t, const Surface& s) {
    TextureDesc d;
    if (t.depth || !Describe(s.header, d) || Format(d.format).depth || Format(d.format).compressed) return;
    std::vector<uint8_t> px;
    uint32_t pitch;
    DecodeLevel(d, 0, 0, static_cast<const uint8_t*>(kernel::HostPtr(d.data)), nullptr, px, pitch);
    cache_.Forget();
    GLsizei uw = GLsizei(std::min(d.width, t.gw)), uh = GLsizei(std::min(d.height, t.gh));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, GLint(pitch / 4));
    if (t.w == t.gw && t.h == t.gh) {
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
    } else {
        // an upscaled target: the pixels at the console's size, then drawn bigger into it
        GLuint from = Scratch(t.gw, t.gh);
        glBindTexture(GL_TEXTURE_2D, scratch_tex_);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
        glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, Framebuffer(&t, nullptr));
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        float kx = float(t.w) / float(t.gw), ky = float(t.h) / float(t.gh);
        glBlitFramebuffer(0, 0, uw, uh, 0, 0, ScaledCoord(uw, kx), ScaledCoord(uh, ky), GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        bound_rt_ = bound_ds_ = nullptr;
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    t.epoch = DirtyEpoch(t.data);
    t.sig = MemSig(t.data, t.bytes);
    LOG_FIRST(8, "gl: CPU pixels uploaded into target %08X", t.data);
    if (std::getenv("GLTRACE")) LOGI("gl: frame %llu CPU pixels into target %08X (format %X %ux%u)", (unsigned long long)frame_, t.data, d.format, d.width, d.height);
}

bool GlBackend::BindTargets(const State& s) {
    Target* rt = EnsureTarget(s.rt, false);
    Target* ds = s.rs[kRsZEnable] || s.rs[kRsStencilEnable] ? EnsureTarget(s.zs, true) : nullptr;
    if (rt && ds && (rt->gw != ds->gw || rt->gh != ds->gh)) ds = nullptr;
    if (!rt && !ds) return false;
    if (rt) {
        if (LatchCpuWrite(*rt) | CpuOverwrote(*rt, frame_)) UploadTarget(*rt, s.rt);
        rt->drawn = true;
    }
    if (ds) {
        ds->drawn = true;
        ds->writes++;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer(rt, ds));
    bound_rt_ = rt;
    bound_ds_ = ds;
    return true;
}

// a depth buffer drawn as colour into another depth buffer's memory: copied as depth
bool GlBackend::DepthCopy(const State& s) {
    TextureDesc d;
    if (!depth_copy_ || !s.rt.header || !s.textures[0] || !Describe(s.textures[0], d) || Format(d.format).depth || d.cube || d.depth != 1) return false;
    uint32_t gw, gh;
    SurfaceSize(s.rt, gw, gh);
    auto di = targets_.find(SizedTargetKey(mem::VirtualFromPhysical(s.rt.data), true, gw, gh));
    auto si = targets_.find(SizedTargetKey(d.data, true, d.width, d.height));
    if (di == targets_.end() || si == targets_.end() || di == si) return false;
    Target &dst = di->second, &src = si->second;
    cache_.Forget();
    glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer(nullptr, &dst));
    glViewport(0, 0, GLsizei(dst.w), GLsizei(dst.h));
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src.tex);
    glBindSampler(0, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    FullScreen(depth_copy_);
    dst.drawn = true;
    dst.writes++;
    bound_rt_ = bound_ds_ = nullptr;
    LOG_FIRST(4, "gl: depth copy %08X to %08X", src.data, dst.data);
    return true;
}

// a copy of the target to read while drawing to it
GLuint GlBackend::Feedback(Target& t) {
    if (!t.fb) {
        cache_.Forget();
        glGenTextures(1, &t.fb);
        glBindTexture(GL_TEXTURE_2D, t.fb);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(t.w), GLsizei(t.h), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    }
    glCopyImageSubData(t.tex, GL_TEXTURE_2D, 0, 0, 0, 0, t.fb, GL_TEXTURE_2D, 0, 0, 0, 0, GLsizei(t.w), GLsizei(t.h), 1);
    return t.fb;
}

void GlBackend::CreateTexture(Tex& tx, const TextureDesc& d, const FormatInfo& fi) {
    if (tx.tex) glDeleteTextures(1, &tx.tex);
    tx = Tex{};
    tx.d = d;
    tx.levels = std::max(d.levels, 1u);
    if (fi.compressed && ((d.width & 3) || (d.height & 3))) tx.levels = 1;
    static const bool no_mips = std::getenv("GL_NOMIPS") != nullptr;  // to compare: the top level only
    if (no_mips) tx.levels = 1;
    tx.kind = d.cube ? GL_TEXTURE_CUBE_MAP : d.depth > 1 ? GL_TEXTURE_3D : GL_TEXTURE_2D;
    cache_.Forget();
    glGenTextures(1, &tx.tex);
    glBindTexture(tx.kind, tx.tex);
    glTexParameteri(tx.kind, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(tx.kind, GL_TEXTURE_MAX_LEVEL, GLint(tx.levels - 1));
    perf_.newtex++;
}

void GlBackend::UploadTexture(Tex& tx, const TextureDesc& d, const FormatInfo& fi, const uint32_t* colours) {
    auto t0 = Clock::now();
    const uint8_t* p = static_cast<const uint8_t*>(kernel::HostPtr(d.data));
    cache_.Forget();
    glBindTexture(tx.kind, tx.tex);
    uint32_t faces = d.cube ? 6 : 1;
    std::vector<uint8_t> px;
    GLenum bc = fi.host == gpu::Host::BC1 ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT : fi.host == gpu::Host::BC2 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
                                                                                              : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    for (uint32_t f = 0; f < faces; f++) {
        GLenum face = d.cube ? GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f) : tx.kind;
        for (uint32_t l = 0; l < tx.levels; l++) {
            uint32_t pitch;
            DecodeLevel(d, l, f, p, colours, px, pitch);
            // GLDUMPTEX=address: that texture's levels as decoded, to gltex_<address>_<level>.tga (uncompressed formats)
            static const uint32_t dump_tex = std::getenv("GLDUMPTEX") ? uint32_t(std::strtoul(std::getenv("GLDUMPTEX"), nullptr, 16)) : 0;
            if (dump_tex && d.data == dump_tex && !fi.compressed && f == 0) {
                uint32_t w = d.linear ? d.width : std::max(d.width >> l, 1u), h = d.linear ? d.height : std::max(d.height >> l, 1u);
                char name[64];
                std::snprintf(name, sizeof name, "gltex_%08X_%u.tga", d.data, l);
                if (FILE* o = std::fopen(name, "wb")) {
                    uint8_t hdr[18] = {0, 0, 2};
                    hdr[12] = uint8_t(w), hdr[13] = uint8_t(w >> 8), hdr[14] = uint8_t(h), hdr[15] = uint8_t(h >> 8), hdr[16] = 32, hdr[17] = 0x28;
                    std::fwrite(hdr, 1, 18, o);
                    std::fwrite(px.data(), 1, size_t(w) * h * 4, o);
                    std::fclose(o);
                }
                LOGI("gl: texture %08X level %u %ux%u format %X palette %s: first texels %08X %08X %08X %08X", d.data, l, w, h, d.format,
                     colours ? "yes" : "no", reinterpret_cast<const uint32_t*>(px.data())[0], reinterpret_cast<const uint32_t*>(px.data())[1],
                     reinterpret_cast<const uint32_t*>(px.data())[2], reinterpret_cast<const uint32_t*>(px.data())[3]);
            }
            uint32_t w = d.linear ? d.width : std::max(d.width >> l, 1u), h = d.linear ? d.height : std::max(d.height >> l, 1u);
            uint32_t z = d.linear ? 1 : std::max(d.depth >> l, 1u);
            perf_.texup_bytes += px.size();
            if (fi.compressed) {
                uint32_t bw = std::max(1u, (w + 3) / 4), bh = std::max(1u, (h + 3) / 4);
                uint32_t pw = tx.levels == 1 ? bw * 4 : w, ph = tx.levels == 1 ? bh * 4 : h;
                if (tx.kind == GL_TEXTURE_3D)
                    glCompressedTexImage3D(tx.kind, GLint(l), bc, GLsizei(pw), GLsizei(ph), GLsizei(z), 0, GLsizei(px.size()), px.data());
                else
                    glCompressedTexImage2D(face, GLint(l), bc, GLsizei(pw), GLsizei(ph), 0, GLsizei(std::min<size_t>(px.size(), size_t(pitch) * bh)), px.data());
            } else if (fi.host == gpu::Host::R32F) {
                glTexImage2D(face, GLint(l), GL_DEPTH_COMPONENT32F, GLsizei(w), GLsizei(h), 0, GL_DEPTH_COMPONENT, GL_FLOAT, px.data());
            } else if (tx.kind == GL_TEXTURE_3D) {
                glTexImage3D(tx.kind, GLint(l), GL_RGBA8, GLsizei(w), GLsizei(h), GLsizei(z), 0, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
            } else {
                glTexImage2D(face, GLint(l), GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_BGRA, GL_UNSIGNED_BYTE, px.data());
            }
        }
    }
    perf_.texups++;
    perf_.textures += Ms(t0);
}

// a texture in guest memory: made again when its layout changed, uploaded again when its bytes did
void GlBackend::BindGuestTexture(const State& s, int stage, const TextureDesc& d, const FormatInfo& fi, DrawTextures& st) {
    TexInfo& info = st.info[stage];
    StagePalette palette;
    ReadStagePalette(s, stage, d, palette);
    uint64_t key = uint64_t(palette.va) << 32 | d.data;
    Tex& tx = textures_[key];
    bool same = tx.tex && tx.d.format == d.format && tx.d.width == d.width && tx.d.height == d.height && tx.d.depth == d.depth &&
                tx.d.levels == d.levels && tx.d.cube == d.cube && tx.d.pitch == d.pitch;
    if (!same) CreateTexture(tx, d, fi);
    // cheap change check once per frame: lock epochs plus a sample of the bytes
    if (tx.frame != frame_ + 1 || !same || tx.palette != palette.hash) {
        tx.frame = frame_ + 1;
        tx.palette = palette.hash;
        uint64_t sig = MemSig(d.data, TotalSize(d)) ^ DirtyEpoch(d.data) ^ palette.hash;
        static const bool verify = std::getenv("GLVERIFY") != nullptr;
        uint64_t full = verify ? Hash(kernel::HostPtr(d.data), TotalSize(d)) : 0;
        if (verify && sig == tx.sig && same && full != tx.full)
            LOGW("gl: frame %llu texture %08X %ux%u format %X changed and the sampled check missed it", (unsigned long long)frame_,
                 d.data, d.width, d.height, d.format);
        if (sig != tx.sig || !same) {
            tx.sig = sig;
            tx.full = full;
            UploadTexture(tx, d, fi, palette.va ? palette.colours : nullptr);
            if (pic_.wide && (d.format == 0x24 || d.format == 0x25) && d.linear) LookAtMovieFrame(d);
        }
    }
    st.tex[stage] = tx.tex;
    st.kind[stage] = tx.kind;
    st.levels[stage] = tx.levels;
    if (fi.depth) info.shadow = ShadowDepthKind(d.format);
    if (d.format == 0x24 || d.format == 0x25) {  // YUY2, UYVY: the game's movie frames
        st.movie = true;
        if (pic_.sharp_movies && info.kind == kTex2D) info.flags |= glsl::kTexSharp;
        if (pic_.wide) {
            MovieFit& m = movies_[d.data];
            m.last = frame_;
            st.movie_fill = m.picture && !m.tall;
        }
    }
}

// A movie frame of the 16:9 picture: its middle, and the bands across its top and bottom eighth that filling the
// screen's width cuts off. Bright enough is picture (luma above 40 of 16..235), else the letterbox's black.
void GlBackend::LookAtMovieFrame(const TextureDesc& d) {
    MovieFit& m = movies_[d.data];
    if (frame_ > m.last + 60) m = MovieFit{};  // not drawn for 2 seconds: another movie
    m.last = frame_;
    if (m.tall || d.width < 16 || d.height < 64) return;
    const uint8_t* p = static_cast<const uint8_t*>(kernel::HostPtr(d.data));
    const uint32_t pitch = d.pitch ? d.pitch : d.width * 2, luma = d.format == 0x24 ? 0 : 1, h = d.height;
    auto bright = [&](uint32_t row) {
        const uint8_t* r = p + size_t(row) * pitch + luma;
        for (uint32_t x = 0; x < d.width; x += 4)
            if (r[x * 2] > 40) return true;
        return false;
    };
    bool middle = false, bands = false;
    for (uint32_t y = h * 3 / 8; y < h * 5 / 8 && !middle; y += 4) middle = bright(y);
    for (uint32_t y = 2; y < h / 8 && !bands; y += 3) bands = bright(y) || bright(h - 1 - y);
    if (bands) {
        m.tall = true;
        LOGI("gl: movie %08X %ux%u has a picture to its edges: 4:3 in the 16:9 picture", d.data, d.width, d.height);
    } else if (middle && !m.picture) {
        m.picture = true;
        LOGI("gl: movie %08X %ux%u is letterboxed: it fills the 16:9 picture's width", d.data, d.width, d.height);
    }
}

void GlBackend::BindTexture(const State& s, int stage, DrawTextures& st) {
    TexInfo& info = st.info[stage];
    info = {};
    TextureDesc d;
    if (!s.textures[size_t(stage)] || !Describe(s.textures[size_t(stage)], d)) return;
    const FormatInfo& fi = Format(d.format);
    info.kind = TextureKind(d);
    info.rect = d.linear;
    // rendered by the GPU: sample the target itself; DXT data loaded over a target's memory is not it
    auto tit = targets_.find(SizedTargetKey(d.data, fi.depth, d.width, d.height));
    if (tit != targets_.end() && !d.cube && d.depth == 1 && !fi.compressed) {
        Target& t = tit->second;
        if (&t == bound_ds_) return;  // the bound depth buffer: unbound, as the D3D12 path leaves it
        static std::set<uint64_t> seen;
        if (seen.insert(uint64_t(t.data) << 32 ^ uint64_t(d.format) << 24 ^ uint64_t(d.width) << 12 ^ d.height).second)
            LOGI("gl: frame %llu stage %d reads target %08X %ux%u format %X (texture format %X %ux%u%s)", (unsigned long long)frame_,
                 stage, t.data, t.gw, t.gh, t.format, d.format, d.width, d.height, d.linear ? " linear" : "");
        st.rt[stage] = true;
        info.flags |= kTexTarget;
        info.kind = kTex2D;
        if (!t.depth && (LatchCpuWrite(t) | CpuOverwrote(t, frame_))) {
            Surface su;
            su.header = s.textures[size_t(stage)];
            UploadTarget(t, su);
        }
        if (t.depth) info.shadow = ShadowDepthKind(d.format);
        // a pass shrinking an upscaled target averages each tap over console texels, else its taps skip texels and
        // the glow chain flickers (d3d12.cpp's BindTargetTexture)
        float kx = float(t.w) / float(t.gw), ky = float(t.h) / float(t.gh);
        if (!t.depth && std::max(kx, ky) > kUpscaledMin && bound_rt_ && bound_rt_ != &t &&
            (t.gw > bound_rt_->gw || t.gh > bound_rt_->gh)) {
            info.flags |= kTexWide;
            st.wide[stage][0] = kx;
            st.wide[stage][1] = ky;
        }
        // the console reads the pixels it is about to overwrite: give the draw a copy
        if (&t == bound_rt_) {
            auto tf = Clock::now();
            st.tex[stage] = Feedback(t);
            perf_.t_feedback += Ms(tf);
            perf_.feedbacks++;
        } else {
            st.tex[stage] = t.tex;
        }
        st.kind[stage] = GL_TEXTURE_2D;
        target_used_[t.data] = frame_;
        return;
    }
    // a depth buffer read as colour: its words as the console has them in memory, which the GPU's depth isn't
    if (!fi.depth && !fi.compressed && !d.cube && d.depth == 1 && Format(d.format).bits == 32) {
        auto zit = targets_.find(SizedTargetKey(d.data, true, d.width, d.height));
        if (zit != targets_.end() && zit->second.gw == d.width && zit->second.gh == d.height && zit->second.writes) {
            if (GLuint tex = DepthAsColour(zit->second)) {
                st.rt[stage] = true;
                info.flags |= kTexTarget;
                info.kind = kTex2D;
                st.tex[stage] = tex;
                st.kind[stage] = GL_TEXTURE_2D;
                return;
            }
        }
    }
    auto tg = Clock::now();
    BindGuestTexture(s, stage, d, fi, st);
    perf_.t_guest += Ms(tg);
}

GLuint GlBackend::DepthAsColour(Target& t) {
    if (!depth_colour_) return 0;
    if (!t.zcolour) {
        glGenTextures(1, &t.zcolour);
        glBindTexture(GL_TEXTURE_2D, t.zcolour);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(t.w), GLsizei(t.h), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glGenFramebuffers(1, &t.zcolour_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, t.zcolour_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.zcolour, 0);
        LOGI("gl: depth buffer %08X (%ux%u) read as colour", t.data, t.gw, t.gh);
    }
    if (t.zcolour_writes != t.writes) {
        t.zcolour_writes = t.writes;
        cache_.Forget();
        glBindFramebuffer(GL_FRAMEBUFFER, t.zcolour_fbo);
        glViewport(0, 0, GLsizei(t.w), GLsizei(t.h));
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_CULL_FACE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glBindSampler(0, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        FullScreen(depth_colour_);
        perf_.zcolours++;
    }
    return t.zcolour;
}

GLuint GlBackend::Sampler(const State& s, int i, const DrawTextures& st) {
    const auto& t = s.tss[size_t(i)];
    uint32_t mag = t[kTssMagFilter], min = t[kTssMinFilter], mip = t[kTssMipFilter];
    bool shadow = st.info[i].shadow != 0;
    // anisotropic filtering, when asked for, on mipmapped linear reads
    uint32_t aniso = st.levels[i] > 1 && min >= 2 && !shadow ? std::min(pic_.anisotropy, max_aniso_) : 1u;
    uint32_t key_parts[12] = {mag, min, mip, t[kTssAddressU], t[kTssAddressV], t[kTssAddressW], t[kTssMipLodBias], t[kTssMaxMipLevel],
                              t[kTssBorderColor], shadow ? s.rs[kRsShadowFunc] | 0x10000u : 0u, st.levels[i] > 1 ? 1u : 0u, aniso};
    uint64_t key = Hash(key_parts, sizeof(key_parts));
    auto it = samplers_.find(key);
    if (it != samplers_.end()) return it->second;
    GLuint sm;
    glGenSamplers(1, &sm);
    auto lin = [](uint32_t f) { return f >= 2; };
    GLint fmin;
    if (st.levels[i] <= 1) fmin = lin(min) ? GL_LINEAR : GL_NEAREST;
    else if (mip == 2) fmin = lin(min) ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR;
    else fmin = lin(min) ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST;
    glSamplerParameteri(sm, GL_TEXTURE_MIN_FILTER, fmin);
    glSamplerParameteri(sm, GL_TEXTURE_MAG_FILTER, lin(mag) ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(sm, GL_TEXTURE_WRAP_S, Address(t[kTssAddressU]));
    glSamplerParameteri(sm, GL_TEXTURE_WRAP_T, Address(t[kTssAddressV]));
    glSamplerParameteri(sm, GL_TEXTURE_WRAP_R, Address(t[kTssAddressW]));
    glSamplerParameterf(sm, GL_TEXTURE_LOD_BIAS, Bits(t[kTssMipLodBias]));
    glSamplerParameterf(sm, GL_TEXTURE_MIN_LOD, float(t[kTssMaxMipLevel]));
    glSamplerParameterf(sm, GL_TEXTURE_MAX_LOD, mip ? 1000.0f : float(t[kTssMaxMipLevel]));
    float border[4];
    Color(t[kTssBorderColor], border);
    glSamplerParameterfv(sm, GL_TEXTURE_BORDER_COLOR, border);
    if (aniso > 1) glSamplerParameterf(sm, 0x84FE, float(aniso));  // GL_TEXTURE_MAX_ANISOTROPY
    if (shadow) {
        // the console tests texel OP r, GL tests r OP texel
        static const uint8_t swap[8] = {0, 4, 2, 6, 1, 5, 3, 7};
        glSamplerParameteri(sm, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glSamplerParameteri(sm, GL_TEXTURE_COMPARE_FUNC, GLint(0x200 + swap[CmpIndex(s.rs[kRsShadowFunc])]));
        GLint f = lin(min) || lin(mag) ? GL_LINEAR : GL_NEAREST;
        glSamplerParameteri(sm, GL_TEXTURE_MIN_FILTER, f);
        glSamplerParameteri(sm, GL_TEXTURE_MAG_FILTER, f);
    }
    samplers_[key] = sm;
    return sm;
}

GLuint GlBackend::Program(const State& s, const Assembled& a, const DrawShaders& sh, const PixelKey& pk) {
    auto key = std::make_pair(sh.vkey, sh.pkey);
    auto it = programs_.find(key);
    if (it != programs_.end()) return it->second;
    auto t0 = Clock::now();
    // by the sources' text: a program built ahead from the shader list, or one another key already made
    std::string vsrc = sh.prog ? glsl::VertexProgram(s.vs->program, a.regs, a.decode, sh.quad)
                               : glsl::FixedVertex(a.regs, a.decode, a.pretransformed, sh.fk, sh.quad);
    std::string fsrc = glsl::Pixel(pk);
    uint64_t vh = Hash(vsrc.data(), vsrc.size()), fh = Hash(fsrc.data(), fsrc.size());
    auto built = by_source_.find({vh, fh});
    GLuint p = 0;
    if (built != by_source_.end()) {
        p = built->second;
    } else {
        GLuint& vs = vshaders_[vh];
        if (!vs) vs = Compile(GL_VERTEX_SHADER, vsrc);
        GLuint& fs = fshaders_[fh];
        if (!fs) fs = Compile(GL_FRAGMENT_SHADER, fsrc);
        p = Link(vs, fs);
        by_source_[{vh, fh}] = p;
        if (p) shader_list_.Add(vh, vsrc, fh, fsrc);
        perf_.programs++;
    }
    programs_[key] = p;
    perf_.shaders += Ms(t0);
    return p;
}

void GlBackend::ApplyState(const State& s, const Assembled& a) {
    StateCache& c = cache_;
    const Target& bt = bound_rt_ ? *bound_rt_ : *bound_ds_;
    GLsizei w = GLsizei(bt.w), h = GLsizei(bt.h);
    float kx = float(bt.w) / float(bt.gw), ky = float(bt.h) / float(bt.gh);  // host pixels per console pixel
    const GLint vp[4] = {0, 0, w, h};
    if (std::memcmp(c.vp, vp, sizeof vp)) {
        glViewport(0, 0, w, h);
        std::memcpy(c.vp, vp, sizeof vp);
    }
    // the guest viewport is in the shader; the scissor clips to it, rows in console order
    int x0 = int(s.viewport.x), y0 = int(s.viewport.y), x1 = int(s.viewport.x + s.viewport.w), y1 = int(s.viewport.y + s.viewport.h);
    if (s.scissor_count) {
        x0 = std::max(x0, int(s.scissors[0]));
        y0 = std::max(y0, int(s.scissors[1]));
        x1 = std::min(x1, int(s.scissors[2]));
        y1 = std::min(y1, int(s.scissors[3]));
    }
    x0 *= int(s.aa_x), x1 *= int(s.aa_x), y0 *= int(s.aa_y), y1 *= int(s.aa_y);  // samples
    x0 = std::clamp(ScaledCoord(x0, kx), 0, int(w));
    x1 = std::clamp(ScaledCoord(x1, kx), 0, int(w));
    y0 = std::clamp(ScaledCoord(y0, ky), 0, int(h));
    y1 = std::clamp(ScaledCoord(y1, ky), 0, int(h));
    if (Changed(c.scissor, int8_t(1))) glEnable(GL_SCISSOR_TEST);
    const GLint sc[4] = {x0, y0, std::max(x1 - x0, 0), std::max(y1 - y0, 0)};
    if (std::memcmp(c.sc, sc, sizeof sc)) {
        glScissor(sc[0], sc[1], sc[2], sc[3]);
        std::memcpy(c.sc, sc, sizeof sc);
    }
    // blend and colour writes
    bool blend = SimpleState(s, kMBlendEnable) != 0;
    if (Changed(c.blend, int8_t(blend))) blend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
    if (blend) {
        GLenum src = BlendFactor(SimpleState(s, kMSrcBlend)), dst = BlendFactor(SimpleState(s, kMDestBlend));
        if (c.bsrc != src || c.bdst != dst) {
            glBlendFunc(src, dst);
            c.bsrc = src;
            c.bdst = dst;
        }
        if (Changed(c.beq, GLenum(BlendEquation(SimpleState(s, kMBlendOp))))) glBlendEquation(c.beq);
        float bf[4];
        Color(SimpleState(s, kMBlendColor), bf);
        if (std::memcmp(c.bcolor, bf, sizeof bf)) {
            glBlendColor(bf[0], bf[1], bf[2], bf[3]);
            std::memcpy(c.bcolor, bf, sizeof bf);
        }
    }
    uint32_t cw = SimpleState(s, kMColorWriteEnable);
    const GLboolean cm[4] = {GLboolean((cw >> 16) & 1), GLboolean((cw >> 8) & 1), GLboolean(cw & 1), GLboolean((cw >> 24) & 1)};
    if (std::memcmp(c.cmask, cm, sizeof cm)) {
        glColorMask(cm[0], cm[1], cm[2], cm[3]);
        std::memcpy(c.cmask, cm, sizeof cm);
    }
    // depth and stencil, on a bound depth buffer only
    bool depth = bound_ds_ && s.rs[kRsZEnable];
    if (Changed(c.depth, int8_t(depth))) depth ? glEnable(GL_DEPTH_TEST) : glDisable(GL_DEPTH_TEST);
    if (depth && Changed(c.zfunc, GLenum(Cmp(SimpleState(s, kMZFunc))))) glDepthFunc(c.zfunc);
    if (Changed(c.zmask, GLboolean(depth && SimpleState(s, kMZWriteEnable) ? GL_TRUE : GL_FALSE))) glDepthMask(c.zmask);
    bool stencil = bound_ds_ && s.rs[kRsStencilEnable];
    if (Changed(c.stencil, int8_t(stencil))) stencil ? glEnable(GL_STENCIL_TEST) : glDisable(GL_STENCIL_TEST);
    if (stencil) {
        GLenum f = Cmp(SimpleState(s, kMStencilFunc));
        GLint ref = GLint(SimpleState(s, kMStencilRef) & 0xFF);
        GLuint mask = SimpleState(s, kMStencilMask) & 0xFF;
        if (c.sfunc != f || c.sref != ref || c.smask != mask) {
            glStencilFunc(f, ref, mask);
            c.sfunc = f;
            c.sref = ref;
            c.smask = mask;
        }
        if (Changed(c.swmask, GLuint(SimpleState(s, kMStencilWriteMask) & 0xFF))) glStencilMask(c.swmask);
        GLenum fail = StencilOp(s.rs[kRsStencilFail]), zfail = StencilOp(SimpleState(s, kMStencilZFail)),
               pass = StencilOp(SimpleState(s, kMStencilPass));
        if (c.sfail != fail || c.szfail != zfail || c.spass != pass) {
            glStencilOp(fail, zfail, pass);
            c.sfail = fail;
            c.szfail = zfail;
            c.spass = pass;
        }
    }
    // polygon offset: bias in 24 bit depth units, slope per pixel (a console pixel's: the slope per host pixel is
    // smaller on an upscaled target)
    bool offset = bound_ds_ && a.topology == Topology::Triangles && SimpleState(s, kMSolidOffsetEnable);
    if (Changed(c.poffset, int8_t(offset))) offset ? glEnable(GL_POLYGON_OFFSET_FILL) : glDisable(GL_POLYGON_OFFSET_FILL);
    if (offset) {
        float factor = Bits(SimpleState(s, kMSlopeScale)) * std::max(kx, ky), units = std::round(Bits(SimpleState(s, kMDepthOffset)) * kDepth24Max / s.zscale);
        if (c.pfactor != factor || c.punits != units) {
            glPolygonOffset(factor, units);
            c.pfactor = factor;
            c.punits = units;
        }
    }
    // culling: the console's clockwise on screen is GL's counter clockwise here, the rows being kept top down.
    // D3D12's front: counter clockwise when clockwise ones are culled, else clockwise
    uint32_t cull = s.rs[kRsCullMode];
    if (Changed(c.front, GLenum(cull != 0x900 ? GL_CCW : GL_CW))) glFrontFace(c.front);
    bool culled = cull && a.topology == Topology::Triangles;
    if (Changed(c.cull, int8_t(culled))) culled ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
    if (culled && Changed(c.cullface, GLenum(GL_BACK))) glCullFace(GL_BACK);
    uint32_t fill = s.rs[kRsFillMode];
    if (Changed(c.poly, GLenum(fill == 0x1B01 ? GL_LINE : fill == 0x1B00 ? GL_POINT : GL_FILL))) glPolygonMode(GL_FRONT_AND_BACK, c.poly);
}

// The game's 16:9 picture: what it draws flat on a frame sized target (the HUD, menus, text) is kept 4:3 in the middle.
// A small draw's box decides (reference::ScreenBox): one from the top to the bottom, or across the whole width and
// reaching the top or the bottom, stays across the screen (full screen passes, also drawn in halves, as the shadows'
// darkening; fades, bars along the top or bottom) unless it shows a picture (menus' layers, the title's logo), others
// are narrowed. In the close view (Picture::hud) the narrowed ones are also that much bigger, pictures from the top to
// the bottom too (a menu's art is drawn with its logo: they keep their places).
// A bigger draw is left to the vertex shader: every flat vertex narrowed but those on the left and right edges. Movie
// frames are narrowed whole, to stay 4:3, but for the letterboxed ones (MovieFit), enlarged to the screen's width.
void GlBackend::Squeeze(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices, const DrawTextures& st,
                        uint64_t vkey) {
    squeeze_ = squeeze_all_ = 0;
    if (!pic_.wide || !bound_rt_ || bound_rt_->gw != guest_w_ || bound_rt_->gh != guest_h_) return;
    // the close view's HUD bigger (taller too: VsEpilogue scales the height by squeeze_ over 3/4), but movies
    squeeze_ = st.movie ? kWideSqueeze : kWideSqueeze * pic_.hud;
    if (st.movie) {
        if (st.movie_fill) {
            // across the whole width, and 4/3 as tall about the middle: the frame enlarged, its bands off the screen
            squeeze_ = 0;
            const GLint w = GLint(bound_rt_->w), h = GLint(bound_rt_->h), vh = h * 4 / 3;
            const GLint vp[4] = {0, -(vh - h) / 2, w, vh};
            if (std::memcmp(cache_.vp, vp, sizeof vp)) {
                glViewport(vp[0], vp[1], vp[2], vp[3]);
                std::memcpy(cache_.vp, vp, sizeof vp);
            }
        }
        return;
    }
    constexpr uint32_t kSmallDraw = 24;
    float box[4];
    bool flat = false;
    static const long trace0 = std::getenv("GLSQUEEZE") ? std::atol(std::getenv("GLSQUEEZE")) : -1;
    float uv[4] = {}, zr[2] = {};
    auto t0 = Clock::now();
    bool boxed = false;
    const Assembled& a = asm_;
    constexpr uint64_t kNotFlatFrames = 30;  // then checked again
    if (a.vertex_count <= kSmallDraw && count <= kSmallDraw * 3) {
        // the game's own buffers (the guest's vertex buffers and indices), not the copies made of them for the draw
        const uint64_t id[5] = {vkey, uint64_t(prim) << 32 | start, uint64_t(count) << 32 | a.vertex_count,
                                uint64_t(s.base_vertex) << 32 | s.index_data, uint64_t(uintptr_t(indices))};
        uint64_t key = Hash(s.streams.data(), sizeof(s.streams), Hash(id, sizeof id));
        // and the first vertex's bytes: draws from the game's shared scratch buffer (its DrawPrimitiveUP) differ there
        if (a.buffer_count && a.buffers[0].src) key = Hash(a.buffers[0].src, std::min<size_t>(a.buffers[0].bytes, 64), key);
        auto known = not_flat_.find(key);
        if (known != not_flat_.end() && frame_ - known->second < kNotFlatFrames) {
            boxed = true;
            flat = false;
            perf_.box_hits++;
        } else {
            boxed = reference::ScreenBox(s, prim, start, count, indices, kSmallDraw, box, flat, uv, zr);
            if (boxed && !flat) {
                if (not_flat_.size() > 16384) not_flat_.clear();
                not_flat_[key] = frame_;
            } else if (known != not_flat_.end()) {
                not_flat_.erase(known);
            }
        }
    }
    perf_.squeeze += Ms(t0);
    perf_.boxes += boxed;
    if (!boxed) {
        if (long(frame_) == trace0)
            LOGI("gl: squeeze draw %llu: %u vertices, left to the shader; viewport %u %u %u %u", (unsigned long long)frame_draws_, count,
                 s.viewport.x, s.viewport.y, s.viewport.w, s.viewport.h);
        return;
    }
    if (!flat) {
        if (long(frame_) == trace0)
            LOGI("gl: squeeze draw %llu: not flat; viewport %u %u %u %u", (unsigned long long)frame_draws_, s.viewport.x, s.viewport.y,
                 s.viewport.w, s.viewport.h);
        squeeze_ = 0;
        return;
    }
    const float w = float(guest_w_), h = float(guest_h_);
    bool across = box[0] <= 1.0f && box[2] >= w - 1.0f, top = box[1] <= 1.0f, bottom = box[3] >= h - 1.0f;
    // but a picture over the whole screen (a menu's layers, the title's logo) is the game's art: kept 4:3 too
    TextureDesc d;
    bool art = !st.rt[0] && s.textures[0] && Describe(s.textures[0], d) && d.width >= 32 && d.height >= 32;
    if (((across && (top || bottom)) || (top && bottom)) && !art) squeeze_ = 0;
    else squeeze_all_ = 1;
    // GLSQUEEZE=frame: that frame's small flat draws and what was made of them
    static const long trace = std::getenv("GLSQUEEZE") ? std::atol(std::getenv("GLSQUEEZE")) : -1;
    if (long(frame_) == trace) {
        bool tex = s.textures[0] && Describe(s.textures[0], d);
        LOGI("gl: squeeze draw %llu box %.1f %.1f %.1f %.1f: %s; t0 %08X %ux%u format %X%s uv %.3f %.3f %.3f %.3f address %u %u, "
             "blend %u %X %X, z %.4f..%.4f zenable %u zwrite %u vs %08X", (unsigned long long)frame_draws_, box[0], box[1], box[2], box[3], squeeze_ ? "4:3" : "across",
             tex ? d.data : 0, tex ? d.width : 0, tex ? d.height : 0, tex ? d.format : 0, st.rt[0] ? " (target)" : "", uv[0], uv[1],
             uv[2], uv[3], s.tss[0][kTssAddressU], s.tss[0][kTssAddressV], SimpleState(s, kMBlendEnable), SimpleState(s, kMSrcBlend),
             SimpleState(s, kMDestBlend), zr[0], zr[1], s.rs[kRsZEnable], SimpleState(s, kMZWriteEnable), s.vs_handle);
    }
}

void GlBackend::UploadConstants(const State& s, const DrawShaders& sh, const DrawTextures& st, uint32_t gw, uint32_t gh) {
    DrawConstants c{};
    FillSurfaceConstants(s, gw, gh, c);
    FillFogConstants(s, sh.prog, c);
    FillCombinerConstants(s, c);
    for (int i = 0; i < 4; i++) {
        TextureDesc d;
        if (s.textures[size_t(i)] && Describe(s.textures[size_t(i)], d)) {
            c.texsize[i][0] = float(d.width);
            c.texsize[i][1] = float(d.height);
        }
        // the XDK's screen space offset puts the console's positions half a pixel right and down of the host's,
        // unless a program writes them without c-37: render target reads move back that far
        if (st.rt[i]) c.rtshift[i] = (!sh.prog || ReadsViewportOffset(s.vs->program)) ? -0.5f : 0.0f;
        const auto& t = s.tss[size_t(i)];
        c.bump[i][0] = Bits(t[kTssBumpEnvMat00]);
        c.bump[i][1] = Bits(t[kTssBumpEnvMat01]);
        c.bump[i][2] = Bits(t[kTssBumpEnvMat10]);
        c.bump[i][3] = Bits(t[kTssBumpEnvMat11]);
        c.bumpl[i][0] = Bits(t[kTssBumpEnvLScale]);
        c.bumpl[i][1] = Bits(t[kTssBumpEnvLOffset]);
        // kTexWide: n x n taps over a box kGlowBoxTexels console texels across (d3d12.cpp's FillTexelConstants)
        if ((st.info[i].flags & kTexWide) && c.texsize[i][0] > 0 && c.texsize[i][1] > 0) {
            float n = std::ceil(kGlowBoxTexels * std::max(st.wide[i][0], st.wide[i][1]) * 0.5f);
            c.spread[i][0] = kGlowBoxTexels / (n * c.texsize[i][0]);
            c.spread[i][1] = kGlowBoxTexels / (n * c.texsize[i][1]);
            c.spread[i][2] = n;
        }
    }
    // host pixels per console pixel on the bound target, for the render target shift (glsl.cpp's TexUv); in the
    // game's 16:9 picture what it draws flat on a frame sized target is kept 4:3 in the middle, movie frames to the
    // edges too (VsEpilogue)
    const Target& bt = bound_rt_ ? *bound_rt_ : *bound_ds_;
    c.ext[0] = float(bt.w) / float(bt.gw);
    c.ext[1] = float(bt.h) / float(bt.gh);
    if (squeeze_ > 0) {
        c.ext[2] = squeeze_;
        c.ext[3] = st.movie ? 1.0f : squeeze_all_;
    }
    if (sh.fixed_transform) {
        FillTransformConstants(s, gw, gh, c);
        FillLightConstants(s, sh.fk, c);
    }
    if (raw_probe_) c.misc[1] = 7.0f;  // GLPROBE_RAW: no alpha test
    // the same constants as the last draw's are drawn from where they are
    if (!uniforms_.Live(vsc_at_, vsc_lap_) || std::memcmp(last_vsc_.data(), s.vsc.data(), sizeof(s.vsc))) {
        vsc_at_ = uniforms_.Put(s.vsc.data(), sizeof(s.vsc), size_t(ubo_align_));
        vsc_lap_ = uniforms_.lap;
        last_vsc_ = s.vsc;
    }
    if (!uniforms_.Live(dc_at_, dc_lap_) || std::memcmp(&last_dc_, &c, sizeof(c))) {
        dc_at_ = uniforms_.Put(&c, sizeof(c), size_t(ubo_align_));
        dc_lap_ = uniforms_.lap;
        last_dc_ = c;
    }
    StateCache& k = cache_;
    if (k.ubo_buf[0] != uniforms_.buf || k.ubo_at[0] != GLintptr(vsc_at_)) {
        glBindBufferRange(GL_UNIFORM_BUFFER, 0, uniforms_.buf, GLintptr(vsc_at_), sizeof(s.vsc));
        k.ubo_buf[0] = uniforms_.buf;
        k.ubo_at[0] = GLintptr(vsc_at_);
    }
    if (k.ubo_buf[1] != uniforms_.buf || k.ubo_at[1] != GLintptr(dc_at_)) {
        glBindBufferRange(GL_UNIFORM_BUFFER, 1, uniforms_.buf, GLintptr(dc_at_), sizeof(c));
        k.ubo_buf[1] = uniforms_.buf;
        k.ubo_at[1] = GLintptr(dc_at_);
    }
}

void GlBackend::DrawGeometry(const Assembled& a) {
    if (!a.regs || !a.buffer_count || (!a.index_count && !a.draw_count)) return;
    // the vertices: the title's own bytes, or the CPU's float4 copy when the input assembler cannot read them
    for (uint32_t b = 0; b < a.buffer_count; b++) {
        const VertexBuffer& vb = a.buffers[b];
        if (!vb.src || !vb.bytes || !vb.stride) return;
        size_t at = vertices_.Put(vb.src, vb.bytes, 16);
        glBindVertexBuffer(GLuint(b), vertices_.buf, GLintptr(at), GLsizei(vb.stride));
    }
    // the registers' layout stays while it is the same; only the buffers' places move
    StateCache& c = cache_;
    StateCache::Layout lay;
    std::memset(&lay, 0, sizeof lay);  // padding too: compared bytewise
    lay.regs = a.regs;
    lay.decode = a.decode;
    for (int r = 0; r < 16; r++)
        if ((a.regs >> r) & 1) lay.el[r] = a.elements[size_t(r)];
    if (std::memcmp(&lay, &c.layout, sizeof lay)) {
        for (int r = 0; r < 16; r++) {
            if ((a.regs >> r) & 1) {
                const VertexElement& e = lay.el[r];
                AttribFormat f = GlFormat(e.format, uint32_t(a.decode >> (r * 4)) & 15);
                glEnableVertexAttribArray(GLuint(r));
                if (f.integer)
                    glVertexAttribIFormat(GLuint(r), f.size, f.type, e.offset);
                else
                    glVertexAttribFormat(GLuint(r), f.size, f.type, f.normalized, e.offset);
                glVertexAttribBinding(GLuint(r), e.buffer);
            } else {
                glDisableVertexAttribArray(GLuint(r));
            }
        }
        std::memcpy(&c.layout, &lay, sizeof lay);
    }
    GLenum mode = a.topology == Topology::Points ? GL_POINTS
                  : a.topology == Topology::Lines ? (a.strip ? GL_LINE_STRIP : GL_LINES)
                                                  : (a.strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES);
    if (a.index_count) {
        size_t ibytes = size_t(a.index_count) * (a.index16 ? 2 : 4);
        size_t iat = indices_.Put(a.index_src, ibytes, 4);
        if (Changed(c.ibuf, indices_.buf)) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_.buf);
        GLenum type = a.index16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;
        if (a.base_vertex)
            glDrawElementsBaseVertex(mode, GLsizei(a.index_count), type, reinterpret_cast<const void*>(iat), a.base_vertex);
        else
            glDrawElements(mode, GLsizei(a.index_count), type, reinterpret_cast<const void*>(iat));
    } else {
        glDrawArrays(mode, 0, GLsizei(a.draw_count));
    }
    perf_.verts += a.vertex_count;
}

void GlBackend::Draw(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) {
    Own();
    auto t0 = Clock::now();
    perf_.draws++;
    frame_draws_++;
    if (DepthCopy(s)) return;
    Assembled& a = asm_;
    auto ta = Clock::now();
    // GL_CONVERTED=1: every vertex converted on the CPU, to compare
    static const bool raw = !std::getenv("GL_CONVERTED");
    bool assembled = Assemble(s, prim, start, count, indices, a, raw);
    perf_.assemble += Ms(ta);
    if (!assembled || (!a.index_count && !a.draw_count)) return;
    if (a.topology == Topology::Points)  // drawn a pixel a point: sprites and sizes are not drawn yet
        LOG_FIRST(8, "gl: %u points, size %g, sprites %u, scale %u", a.draw_count ? a.draw_count : a.index_count,
                  Bits(s.rs[kRsPointSize]), s.rs[kRsPointSpriteEnable], s.rs[kRsPointScaleEnable]);
    auto tq0 = Clock::now();
    if (!BindTargets(s)) return;
    DrawShaders sh = ClassifyShaders(s, a, count);
    sh.vkey = VertexKey(s, a, sh);
    auto tq1 = Clock::now();
    perf_.d_setup += Ms(tq0);
    DrawTextures st;
    for (int i = 0; i < 4; i++) BindTexture(s, i, st);
    perf_.d_tex += Ms(tq1);
    // GLSKIPTEX=address: draws reading that texture left out, to see which they are
    static const uint32_t skip_tex = std::getenv("GLSKIPTEX") ? uint32_t(std::strtoul(std::getenv("GLSKIPTEX"), nullptr, 16)) : 0;
    if (skip_tex)
        for (int i = 0; i < 4; i++) {
            TextureDesc td;
            if (s.textures[size_t(i)] && Describe(s.textures[size_t(i)], td) && td.data == skip_tex) {
                LOG_FIRST(16, "gl: frame %llu draw %llu skipped: stage %d reads %08X %ux%u format %X", (unsigned long long)frame_,
                          (unsigned long long)frame_draws_, i, td.data, td.width, td.height, td.format);
                return;
            }
        }
    // a texture's copy may have moved the framebuffer binding
    glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer(bound_rt_, bound_ds_));
    auto tq2 = Clock::now();
    PixelKey pk = MakePixelKey(s, st.info);
    pk.quad = sh.quad;
    sh.pkey = Hash(&pk, sizeof(pk));
    GLuint program = Program(s, a, sh, pk);
    if (!program) return;
    if (Changed(cache_.program, program)) glUseProgram(program);
    auto tq3 = Clock::now();
    perf_.d_prog += Ms(tq2);
    ApplyState(s, a);
    perf_.d_state += Ms(tq3);
    uint32_t gw, gh;
    SurfaceSize(bound_rt_ ? s.rt : s.zs, gw, gh);
    // GLPROBE_RAW=draw: in GLPROBE's frame, that draw without blending, depth, stencil or alpha tests, to see what it
    // shades; GLPROBE_RAW=v<count>: the draws of that many vertices
    static const char* raw_e = std::getenv("GLPROBE_RAW");
    static const long raw_draw = raw_e && raw_e[0] != 'v' ? std::atol(raw_e) : -1;
    static const long raw_verts = raw_e && raw_e[0] == 'v' ? std::atol(raw_e + 1) : -1;
    raw_probe_ = raw_e && (long(frame_draws_) == raw_draw || long(a.vertex_count) == raw_verts) && std::getenv("GLPROBE") &&
                 long(frame_) == std::atol(std::getenv("GLPROBE"));
    Squeeze(s, prim, start, count, indices, st, sh.vkey);
    auto tq4 = Clock::now();
    UploadConstants(s, sh, st, gw, gh);
    auto tq5 = Clock::now();
    perf_.d_consts += Ms(tq4);
    for (int i = 0; i < 4; i++) {
        const TexInfo& info = st.info[i];
        int k = info.kind == kTexCube ? 1 : info.kind == kTex3D ? 2 : 0;
        GLenum kind = k == 1 ? GL_TEXTURE_CUBE_MAP : k == 2 ? GL_TEXTURE_3D : GL_TEXTURE_2D;
        GLuint tex = st.tex[i];
        if (!tex) tex = info.shadow ? shadow_white_ : k == 1 ? white_cube_ : k == 2 ? white_3d_ : white_;
        if (cache_.tex[i][k] != tex) {
            if (Changed(cache_.active, GLint(i))) glActiveTexture(GLenum(GL_TEXTURE0 + i));
            glBindTexture(kind, tex);
            cache_.tex[i][k] = tex;
        }
        GLuint smp = Sampler(s, i, st);
        if (Changed(cache_.sampler[i], smp)) glBindSampler(GLuint(i), smp);
    }
    perf_.d_bind += Ms(tq5);
    // geometry, counted while the title runs a visibility test
    GLuint query = 0;
    if (s.simple[kMCountEnable >> 2]) {
        if (free_queries_.empty()) {
            free_queries_.resize(64);
            glGenQueries(64, free_queries_.data());
        }
        query = free_queries_.back();
        free_queries_.pop_back();
        glBeginQuery(GL_SAMPLES_PASSED, query);
    }
    auto tg = Clock::now();
    bool raw_probe = raw_probe_;
    if (raw_probe) {
        std::string vsrc = sh.prog ? glsl::VertexProgram(s.vs->program, a.regs, a.decode, sh.quad)
                                   : glsl::FixedVertex(a.regs, a.decode, a.pretransformed, sh.fk, sh.quad);
        if (FILE* f = std::fopen("probe_vs.glsl", "w")) std::fputs(vsrc.c_str(), f), std::fclose(f);
        if (FILE* f = std::fopen("probe_fs.glsl", "w")) std::fputs(glsl::Pixel(pk).c_str(), f), std::fclose(f);
        for (int r : {8, 9, 10, 11, 12, 13})
            LOGI("probe: raw c[%d] %g %g %g %g", r, s.vsc[size_t(r)][0], s.vsc[size_t(r)][1], s.vsc[size_t(r)][2], s.vsc[size_t(r)][3]);
        if (a.buffer_count) {
            const float* v = reinterpret_cast<const float*>(a.buffers[0].src);
            LOGI("probe: raw first vertex %g %g %g, stride %u, %u vertices from %u", v[0], v[1], v[2], a.buffers[0].stride,
                 a.vertex_count, a.base_vertex);
        }
        LOGI("probe: raw draw %llu: fill %X back %X two sided %X aa %ux%u alpha test %u func %X ref %u, viewport %u %u %u %u, scissors %u", (unsigned long long)frame_draws_, s.rs[kRsFillMode], s.rs[kRsBackFillMode], s.rs[kRsTwoSidedLighting], s.aa_x, s.aa_y,
             SimpleState(s, kMAlphaTestEnable), SimpleState(s, kMAlphaFunc), SimpleState(s, kMAlphaRef), s.viewport.x, s.viewport.y,
             s.viewport.w, s.viewport.h, s.scissor_count);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_CULL_FACE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        if (std::getenv("GLPROBE_CLAMP")) glEnable(0x864F);  // GL_DEPTH_CLAMP
    }
    GLuint raw_query = 0;
    std::vector<uint32_t> raw_before;
    if (raw_probe && bound_rt_) {
        raw_before.resize(size_t(bound_rt_->w) * bound_rt_->h);
        glReadPixels(0, 0, GLsizei(bound_rt_->w), GLsizei(bound_rt_->h), GL_BGRA, GL_UNSIGNED_BYTE, raw_before.data());
    }
    GLuint raw_prog = 0;
    if (raw_probe && std::getenv("GLPROBE_FRESH")) {  // the draw with its program built again from the sources
        std::string vsrc = sh.prog ? glsl::VertexProgram(s.vs->program, a.regs, a.decode, sh.quad)
                                   : glsl::FixedVertex(a.regs, a.decode, a.pretransformed, sh.fk, sh.quad);
        raw_prog = Link(Compile(GL_VERTEX_SHADER, vsrc), Compile(GL_FRAGMENT_SHADER, glsl::Pixel(pk)));
        glUseProgram(raw_prog);
        LOGI("probe: raw draw %llu: fresh program %u (cached %u)", (unsigned long long)frame_draws_, raw_prog, program);
    }
    if (raw_probe && !query) {
        glGenQueries(1, &raw_query);
        glBeginQuery(GL_SAMPLES_PASSED, raw_query);
    }
    DrawGeometry(a);
    if (raw_probe) {
        if (raw_query) {
            glEndQuery(GL_SAMPLES_PASSED);
            GLuint n = 0;
            glGetQueryObjectuiv(raw_query, GL_QUERY_RESULT, &n);
            LOGI("probe: raw draw %llu: %u samples", (unsigned long long)frame_draws_, n);
            if (!raw_before.empty()) {
                std::vector<uint32_t> after(raw_before.size());
                glReadPixels(0, 0, GLsizei(bound_rt_->w), GLsizei(bound_rt_->h), GL_BGRA, GL_UNSIGNED_BYTE, after.data());
                uint32_t changed = 0, x0 = ~0u, y0 = ~0u, x1 = 0, y1 = 0;  // host pixels
                for (uint32_t y = 0; y < bound_rt_->h; y++)
                    for (uint32_t x = 0; x < bound_rt_->w; x++)
                        if (after[size_t(y) * bound_rt_->w + x] != raw_before[size_t(y) * bound_rt_->w + x]) {
                            changed++;
                            x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
                        }
                LOGI("probe: raw draw %llu: %u pixels changed, in %u %u to %u %u", (unsigned long long)frame_draws_, changed, x0, y0,
                     x1, y1);
            }
            glDeleteQueries(1, &raw_query);
        }
        // every vertex's gl_Position by transform feedback, to probe_pos.txt as console screen x y, depth units, w
        if (glTransformFeedbackVaryings && glBeginTransformFeedback && glEndTransformFeedback && glBindBufferBase &&
            glGetBufferSubData && sh.prog) {
            std::string vsrc = glsl::VertexProgram(s.vs->program, a.regs, a.decode, sh.quad);
            GLuint vs = Compile(GL_VERTEX_SHADER, vsrc), tf = glCreateProgram();
            glAttachShader(tf, vs);
            const char* names[] = {"gl_Position"};
            glTransformFeedbackVaryings(tf, 1, names, 0x8C8C);  // GL_INTERLEAVED_ATTRIBS
            glLinkProgram(tf);
            GLuint buf = 0;
            glGenBuffers(1, &buf);
            glBindBuffer(0x8C8E, buf);  // GL_TRANSFORM_FEEDBACK_BUFFER
            glBufferData(0x8C8E, GLsizeiptr(a.vertex_count) * 16, nullptr, 0x88E1);  // GL_STREAM_READ
            glBindBufferBase(0x8C8E, 0, buf);
            glUseProgram(tf);
            glEnable(0x8C89);  // GL_RASTERIZER_DISCARD
            glBeginTransformFeedback(GL_POINTS);
            glDrawArrays(GL_POINTS, 0, GLsizei(a.vertex_count));
            glEndTransformFeedback();
            glDisable(0x8C89);
            std::vector<float> pos(size_t(a.vertex_count) * 4);
            glGetBufferSubData(0x8C8E, 0, GLsizeiptr(pos.size() * 4), pos.data());
            if (FILE* f = std::fopen("probe_pos.txt", "w")) {
                for (uint32_t i = 0; i < a.vertex_count; i++) {
                    const float* g = &pos[size_t(i) * 4];
                    float w = g[3];
                    std::fprintf(f, "%u %.9g %.9g %.9g %.9g\n", i, (g[0] / w + 1) * 0.5f * float(guest_w_), (1 + g[1] / w) * 0.5f * float(guest_h_),
                                 (g[2] / w + 1) * 0.5f * s.zscale, w);
                }
                std::fclose(f);
            }
            glUseProgram(program);
            glDeleteBuffers(1, &buf);
            glDeleteProgram(tf);
            glDeleteShader(vs);
        }
        glDisable(0x864F);
        cache_.Forget();
    }
    perf_.submit += Ms(tg);
    Probe(s, st, pk);
    if (query) {
        glEndQuery(GL_SAMPLES_PASSED);
        const Target* qt = bound_rt_ ? bound_rt_ : bound_ds_;
        counted_.push_back({query, qt ? float(qt->w) * float(qt->h) / (float(qt->gw) * float(qt->gh)) : 1.0f});
    }
    perf_.draw += Ms(t0);
}

void GlBackend::GetReport(uint32_t va) {
    Own();
    auto t0 = Clock::now();
    perf_.reports++;
    double counted = 0;
    for (auto [q, k] : counted_) {
        GLuint n = 0;
        glGetQueryObjectuiv(q, GL_QUERY_RESULT, &n);
        counted += double(n) / double(k);  // the console counts its own pixels: an upscaled target's come back to them
        free_queries_.push_back(q);
    }
    counted_.clear();
    uint64_t pixels = uint64_t(std::llround(counted));
    kernel::W32(va, uint32_t(frame_));
    kernel::W32(va + 4, 0);
    kernel::W32(va + 8, uint32_t(std::min<uint64_t>(pixels, 0xFFFFFFFF)));
    kernel::W32(va + 12, 0);  // done
    perf_.report += Ms(t0);
}

void GlBackend::Clear(const State& s, uint32_t count, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t stencil) {
    Own();
    auto t0 = Clock::now();
    // GLTRACECLEAR=frame: that frame's clears logged
    static const long trace = std::getenv("GLTRACECLEAR") ? std::atol(std::getenv("GLTRACECLEAR")) : -1;
    if (long(frame_) == trace)
        LOGI("gl: frame %llu draw %llu clear flags %X rects %u z %g stencil %u rt %08X zs %08X viewport %u %u %u %u",
             (unsigned long long)frame_, (unsigned long long)frame_draws_, flags, count, z, stencil,
             mem::VirtualFromPhysical(s.rt.data), mem::VirtualFromPhysical(s.zs.data), s.viewport.x, s.viewport.y, s.viewport.w,
             s.viewport.h);
    Target* rt = (flags & kClearTarget) ? EnsureTarget(s.rt, false) : nullptr;
    Target* ds = (flags & (kClearZ | kClearStencil)) ? EnsureTarget(s.zs, true) : nullptr;
    // pixels the CPU wrote before this clear go in first, a later upload would paint over the clear
    if (rt && (LatchCpuWrite(*rt) | CpuOverwrote(*rt, frame_))) UploadTarget(*rt, s.rt);
    std::vector<std::array<int, 4>> area;
    if (count && rects) {
        for (uint32_t i = 0; i < count; i++) {
            int32_t r[4];
            std::memcpy(r, rects + size_t(i) * 16, 16);
            area.push_back({r[0], r[1], r[2], r[3]});
        }
    } else {
        const auto& v = s.viewport;
        area.push_back({int(v.x), int(v.y), int(v.x + v.w), int(v.y + v.h)});
    }
    cache_.Forget();
    for (Target* t : {rt, ds}) {
        if (!t) continue;
        glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer(t->depth ? nullptr : t, t->depth ? t : nullptr));
        glEnable(GL_SCISSOR_TEST);
        GLbitfield bits = 0;
        if (t->depth) {
            if (flags & kClearZ) {
                glDepthMask(GL_TRUE);
                glClearDepth(std::clamp(z, 0.0f, 1.0f));
                bits |= GL_DEPTH_BUFFER_BIT;
            }
            if (flags & kClearStencil) {
                glStencilMask(0xFF);
                glClearStencil(GLint(stencil & 0xFF));
                bits |= GL_STENCIL_BUFFER_BIT;
            }
        } else {
            float c[4];
            Color(color, c);
            // D3DCLEAR: 0x10 red, 0x20 green, 0x40 blue, 0x80 alpha
            glColorMask(flags & 0x10 ? GL_TRUE : GL_FALSE, flags & 0x20 ? GL_TRUE : GL_FALSE, flags & 0x40 ? GL_TRUE : GL_FALSE,
                        flags & 0x80 ? GL_TRUE : GL_FALSE);
            glClearColor(c[0], c[1], c[2], c[3]);
            bits = GL_COLOR_BUFFER_BIT;
        }
        float kx = float(t->w) / float(t->gw), ky = float(t->h) / float(t->gh);
        for (auto& r : area) {
            int ax = int(s.aa_x), ay = int(s.aa_y);  // the title's pixels to samples, then to the target's
            int x0 = std::clamp(ScaledCoord(r[0] * ax, kx), 0, int(t->w)), y0 = std::clamp(ScaledCoord(r[1] * ay, ky), 0, int(t->h));
            int x1 = std::clamp(ScaledCoord(r[2] * ax, kx), 0, int(t->w)), y1 = std::clamp(ScaledCoord(r[3] * ay, ky), 0, int(t->h));
            if (x1 <= x0 || y1 <= y0) continue;
            glScissor(x0, y0, x1 - x0, y1 - y0);
            glClear(bits);
        }
        t->drawn = true;
        t->writes++;
    }
    bound_rt_ = bound_ds_ = nullptr;
    perf_.clear += Ms(t0);
}

void GlBackend::Copy(const Surface& src, const Surface& dst, uint32_t count, uint32_t src_rects, uint32_t dst_points) {
    Own();
    Target* src_t = FindTarget(src, false);
    if (std::getenv("GLTRACE"))
        LOGI("gl: frame %llu copy %08X%s to %08X, %u rects", (unsigned long long)frame_, mem::VirtualFromPhysical(src.data),
             src_t && src_t->drawn ? " (drawn target)" : "", mem::VirtualFromPhysical(dst.data), count);
    // pixels the CPU made: the copy happens in memory, textures and targets pick it up from there
    if (!src_t || !src_t->drawn) {
        if (!CopySurfaceMemory(src, dst, count, src_rects, dst_points)) LOG_FIRST(8, "gl: CopyRects %08X to %08X skipped", src.data, dst.data);
        else if (Target* dst_t = FindTarget(dst, false)) UploadTarget(*dst_t, dst);
        return;
    }
    Target* dst_t = EnsureTarget(dst, false);
    if (!dst_t || src_t == dst_t) return;
    GLuint from = Framebuffer(src_t, nullptr), to = Framebuffer(dst_t, nullptr);
    cache_.Forget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    bool listed = count && src_rects;
    uint32_t n = listed ? count : 1;
    for (uint32_t i = 0; i < n; i++) {
        int x0 = 0, y0 = 0, x1 = int(std::min(src_t->gw, dst_t->gw)), y1 = int(std::min(src_t->gh, dst_t->gh)), dx = 0, dy = 0;
        if (listed) {
            uint32_t r = src_rects + i * 16;
            x0 = int(kernel::R32(r));
            y0 = int(kernel::R32(r + 4));
            x1 = int(kernel::R32(r + 8));
            y1 = int(kernel::R32(r + 12));
            dx = x0;
            dy = y0;
            if (dst_points) {
                dx = int(kernel::R32(dst_points + i * 8));
                dy = int(kernel::R32(dst_points + i * 8 + 4));
            }
        }
        if (x1 <= x0 || y1 <= y0) continue;
        // in host pixels, the same size at both ends when both targets have the same scale
        float skx = float(src_t->w) / float(src_t->gw), sky = float(src_t->h) / float(src_t->gh);
        float dkx = float(dst_t->w) / float(dst_t->gw), dky = float(dst_t->h) / float(dst_t->gh);
        int sx0 = ScaledCoord(x0, skx), sy0 = ScaledCoord(y0, sky), sx1 = ScaledCoord(x1, skx), sy1 = ScaledCoord(y1, sky);
        int dx0 = ScaledCoord(dx, dkx), dy0 = ScaledCoord(dy, dky);
        bool same = skx == dkx && sky == dky;
        int dx1 = same ? dx0 + (sx1 - sx0) : ScaledCoord(dx + (x1 - x0), dkx), dy1 = same ? dy0 + (sy1 - sy0) : ScaledCoord(dy + (y1 - y0), dky);
        glBlitFramebuffer(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, GL_COLOR_BUFFER_BIT, same ? GL_NEAREST : GL_LINEAR);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    dst_t->drawn = true;
    bound_rt_ = bound_ds_ = nullptr;
}

// the CPU reads a surface the GPU drew: bring the pixels back
void GlBackend::Sync(uint32_t data, uint32_t) {
    Own();
    auto it = targets_.find(uint64_t(data) << 1);
    if (it == targets_.end() || !it->second.drawn || TargetStale(data)) return;
    auto t0 = Clock::now();
    Target& t = it->second;
    std::vector<uint8_t> px(size_t(t.gw) * t.gh * 4);
    if (t.w == t.gw && t.h == t.gh) {
        glBindFramebuffer(GL_FRAMEBUFFER, Framebuffer(&t, nullptr));
    } else {
        // an upscaled target: brought down to the console's size first
        cache_.Forget();
        GLuint to = Scratch(t.gw, t.gh);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, Framebuffer(&t, nullptr));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBlitFramebuffer(0, 0, GLint(t.w), GLint(t.h), 0, 0, GLint(t.gw), GLint(t.gh), GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER, to);
    }
    glReadPixels(0, 0, GLsizei(t.gw), GLsizei(t.gh), GL_BGRA, GL_UNSIGNED_BYTE, px.data());
    bound_rt_ = bound_ds_ = nullptr;
    uint8_t* guest = static_cast<uint8_t*>(kernel::HostPtr(data));
    uint32_t bpp = t.format ? Format(t.format).bits / 8 : 4;
    for (uint32_t y = 0; y < t.gh; y++) {
        uint8_t* row = guest + size_t(y) * t.pitch;
        const uint8_t* src = &px[size_t(y) * t.gw * 4];
        if (bpp == 4) {
            std::memcpy(row, src, t.gw * 4);
        } else if (bpp == 2) {  // R5G6B5
            for (uint32_t x = 0; x < t.gw; x++) {
                const uint8_t* p = src + x * 4;
                uint16_t v = uint16_t((p[2] >> 3) << 11 | (p[1] >> 2) << 5 | (p[0] >> 3));
                std::memcpy(row + x * 2, &v, 2);
            }
        }
    }
    t.read = std::move(px);
    t.drawn = false;
    t.sig = MemSig(t.data, t.bytes);
    perf_.syncs++;
    perf_.sync += Ms(t0);
    LOG_FIRST(8, "gl: target %08X (%ux%u) read back for the CPU", data, t.gw, t.gh);
}

void GlBackend::FullScreen(GLuint program) {
    cache_.Forget();
    glUseProgram(program);
    for (int r = 0; r < 16; r++) glDisableVertexAttribArray(GLuint(r));
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void GlBackend::Blit(GLuint tex, float gamma, bool alpha, bool flip) {
    cache_.Forget();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glBindSampler(0, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, lut_);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(blit_);
    glUniform4f(blit_opts_, gamma, alpha ? 1.0f : 0.0f, flip ? 1.0f : 0.0f, 0.0f);
    FullScreen(blit_);
}

void GlBackend::ReleaseOldTextures() {
    if (frame_ % 60 != 0 || textures_.size() <= 1024) return;
    for (auto it = textures_.begin(); it != textures_.end();) {
        if (it->second.frame + 600 < frame_) {
            glDeleteTextures(1, &it->second.tex);
            it = textures_.erase(it);
        } else {
            ++it;
        }
    }
}

// programs from the shader list, for up to budget_ms
void GlBackend::Warm(double budget_ms) {
    if (!shader_list_.Left()) return;
    auto t0 = Clock::now();
    std::string vsrc, fsrc;
    while (Ms(t0) < budget_ms && shader_list_.Next(vsrc, fsrc)) {
        uint64_t vh = Hash(vsrc.data(), vsrc.size()), fh = Hash(fsrc.data(), fsrc.size());
        if (by_source_.count({vh, fh})) continue;
        GLuint& vs = vshaders_[vh];
        if (!vs) vs = Compile(GL_VERTEX_SHADER, vsrc);
        GLuint& fs = fshaders_[fh];
        if (!fs) fs = Compile(GL_FRAGMENT_SHADER, fsrc);
        by_source_[{vh, fh}] = Link(vs, fs);
        perf_.warmed++;
        total_warmed_++;
    }
    perf_.warm += Ms(t0);
    if (!shader_list_.Left()) LOGI("gl: %llu programs built ahead from the shader list", (unsigned long long)total_warmed_);
}

// a frame that took much longer than the game's pace, and what it was spent on
void GlBackend::LogHitch(double frame_ms) {
    const Perf& a = frame_perf_;
    const Perf& b = perf_;
    double work = (b.draw - a.draw) + (b.clear - a.clear) + (b.sync - a.sync) + (b.report - a.report) + (b.present - a.present) +
                  (b.warm - a.warm);
    double swap = b.swap - a.swap;
    perf_.hitches++;
    if (hitches_logged_++ >= 300) return;
    LOGI("hitch: frame %llu took %.0f ms: GL %.0f ms (shaders %.0f for %llu new, textures %.0f for %llu uploads %.2f MB, "
         "read-backs %.0f, reports %.0f, warm-up %.0f), swap %.0f ms, the rest %.0f ms waiting for the game | %llu draws",
         (unsigned long long)frame_, frame_ms, work, b.shaders - a.shaders, (unsigned long long)(b.programs - a.programs),
         b.textures - a.textures, (unsigned long long)(b.texups - a.texups), double(b.texup_bytes - a.texup_bytes) / 1048576.0,
         b.sync - a.sync, b.report - a.report, b.warm - a.warm, swap, std::max(0.0, frame_ms - work - swap),
         (unsigned long long)(b.draws - a.draws));
}

void GlBackend::LogPerf() {
    perf_frames_++;
    double el = Ms(perf_t_);
    if (el < 5000) return;
    double n = double(perf_frames_);
    const Perf& p = perf_;
    LOGI("perf: draws' parts per frame: targets and keys %.1f ms, textures' checks %.1f, programs %.1f, GL state %.1f, "
         "constants %.1f, texture bindings %.1f (guest textures %.1f, %.1f copies of the target drawn into %.1f, %.1f depth "
         "views)", p.d_setup / n, p.d_tex / n, p.d_prog / n, p.d_state / n, p.d_consts / n, p.d_bind / n, p.t_guest / n,
         double(p.feedbacks) / n, p.t_feedback / n, double(p.zcolours) / n);
    if (p.boxes)
        LOGI("perf: 16:9 picture: %.2f ms a frame for %.0f small draws' boxes (%.0f known in perspective)", p.squeeze / n,
             double(p.boxes) / n, double(p.box_hits) / n);
    if (p.gpu_frames)
        LOGI("perf: the GPU %.1f ms a frame (from swap to swap, its waits for the CPU's commands counted)", p.gpu / double(p.gpu_frames));
    LOGI("perf: %.1f fps, %.1f ms/frame: draws %.1f (assemble %.1f, textures %.1f, shaders %.1f, submit %.1f), clear %.1f, "
         "sync %.1f, reports %.1f, present %.1f, swap %.1f, warm-up %.1f | per frame %.0f draws %.0fk verts %.1f tex uploads "
         "%.2f MB %.1f reports | %llu new textures %llu programs (%llu built ahead) %llu targets %llu read-backs %llu hitches "
         "in %.0f s",
         n * 1000 / el, el / n, p.draw / n, p.assemble / n, p.textures / n, p.shaders / n, p.submit / n, p.clear / n, p.sync / n,
         p.report / n, p.present / n, p.swap / n, p.warm / n, p.draws / n, p.verts / n / 1000, p.texups / n,
         p.texup_bytes / n / 1048576.0, p.reports / n, (unsigned long long)p.newtex, (unsigned long long)p.programs,
         (unsigned long long)p.warmed, (unsigned long long)p.targets, (unsigned long long)p.syncs, (unsigned long long)p.hitches,
         el / 1000);
    // with the render thread: the title's thread, recording the draws, waiting for the render thread, and the rest:
    // the game's own work
    if (g_render_thread) {
        double rec = double(g_perf_capture_ns.exchange(0)) / n / 1e6, wait = double(g_perf_wait_ns.exchange(0)) / n / 1e6;
        double kinds[6];
        for (int i = 0; i < 6; i++) kinds[i] = double(g_perf_wait_kind_ns[i].exchange(0)) / n / 1e6;
        LOGI("perf: game thread per frame: the game %.1f ms, recording %.1f, waiting %.1f (read-backs %.1f, resources %.1f, "
             "fences %.1f, flushes %.1f, copies %.1f, the frame before %.1f), %.1f waits",
             std::max(0.0, el / n - rec - wait), rec, wait, kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5],
             double(g_perf_waits.exchange(0)) / n);
    }
    perf_ = Perf{};
    perf_t_ = Clock::now();
    perf_frames_ = 0;
}

// GLDUMP=n: every colour target as frame n leaves them, as gltarget_<frame>_<address>_<w>x<h>.tga beside the log
// a top row first BGRA image to cap/<name>
void WriteTga(const char* name, uint32_t w, uint32_t h, const uint8_t* px, size_t bytes) {
    FILE* f = std::fopen(name, "wb");
    if (!f) return;
    uint8_t head[18] = {0, 0, 2};
    head[12] = uint8_t(w), head[13] = uint8_t(w >> 8), head[14] = uint8_t(h), head[15] = uint8_t(h >> 8);
    head[16] = 32;
    head[17] = 0x28;  // top row first, 8 alpha bits
    std::fwrite(head, 1, 18, f);
    std::fwrite(px, 1, std::min(bytes, size_t(w) * h * 4), f);
    std::fclose(f);
}

// GLDUMP=frame: every target as the GPU has it (host size) and guest memory under it (guest size)
void DumpTargets(std::unordered_map<uint64_t, Target>& targets, uint64_t frame, GLuint (*fbo)(void*, const Target*), void* self) {
    for (auto& [key, t] : targets) {
        char name[96];
        std::vector<uint8_t> px(size_t(t.w) * t.h * 4);
        if (t.depth) {
            // its colour view, and guest memory under it read as A8R8G8B8 (what the CPU renderer left there)
            if (t.zcolour) {
                glBindFramebuffer(GL_FRAMEBUFFER, t.zcolour_fbo);
                glReadPixels(0, 0, GLsizei(t.w), GLsizei(t.h), GL_BGRA, GL_UNSIGNED_BYTE, px.data());
                std::snprintf(name, sizeof name, "cap/gldepth_%05llu_%08X_%ux%u.tga", (unsigned long long)frame, t.data, t.gw, t.gh);
                WriteTga(name, t.w, t.h, px.data(), px.size());
            }
            std::vector<uint8_t> mem(size_t(t.gw) * t.gh * 4);
            const uint8_t* g = static_cast<const uint8_t*>(kernel::HostPtr(t.data));
            for (uint32_t y = 0; y < t.gh; y++) std::memcpy(&mem[size_t(y) * t.gw * 4], g + size_t(y) * t.pitch, t.gw * 4);
            std::snprintf(name, sizeof name, "cap/gldepth_%05llu_%08X_%ux%u_mem.tga", (unsigned long long)frame, t.data, t.gw, t.gh);
            WriteTga(name, t.gw, t.gh, mem.data(), mem.size());
            continue;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, fbo(self, &t));
        glReadPixels(0, 0, GLsizei(t.w), GLsizei(t.h), GL_BGRA, GL_UNSIGNED_BYTE, px.data());
        std::snprintf(name, sizeof name, "cap/gltarget_%05llu_%08X_%ux%u.tga", (unsigned long long)frame, t.data, t.gw, t.gh);
        WriteTga(name, t.w, t.h, px.data(), px.size());
        // and guest memory under it, decoded as the surface's format: what the CPU renderer would read there
        TextureDesc d;
        d.data = t.data;
        d.format = t.format;
        d.width = t.gw;
        d.height = t.gh;
        d.linear = !Format(t.format).swizzled && !Format(t.format).compressed;
        d.pitch = t.pitch;
        if (!t.format || Format(t.format).compressed || Format(t.format).depth) continue;
        std::vector<uint8_t> mem;
        uint32_t pitch;
        DecodeLevel(d, 0, 0, static_cast<const uint8_t*>(kernel::HostPtr(t.data)), nullptr, mem, pitch);
        std::snprintf(name, sizeof name, "cap/gltarget_%05llu_%08X_%ux%u_mem.tga", (unsigned long long)frame, t.data, t.gw, t.gh);
        WriteTga(name, t.gw, t.gh, mem.data(), mem.size());
    }
}

void GlBackend::Present(const Surface& front) {
    Own();
    auto t0 = Clock::now();
    static const long dump = std::getenv("GLDUMP") ? std::atol(std::getenv("GLDUMP")) : -1;
    if (long(frame_) == dump)
        DumpTargets(targets_, frame_, [](void* self, const Target* t) { return static_cast<GlBackend*>(self)->Framebuffer(t, nullptr); }, this);
    Target* t = EnsureTarget(front, false);
    if (t && (LatchCpuWrite(*t) | CpuOverwrote(*t, frame_))) UploadTarget(*t, front);
    if (ramp_dirty_) {
        ramp_dirty_ = false;
        uint8_t px[256 * 4];
        bool identity = true;
        for (int i = 0; i < 256; i++) {
            px[i * 4] = ramp_[512 + i];
            px[i * 4 + 1] = ramp_[256 + i];
            px[i * 4 + 2] = ramp_[i];
            px[i * 4 + 3] = 255;
            identity &= ramp_[i] == i && ramp_[256 + i] == i && ramp_[512 + i] == i;
        }
        gamma_ = !identity;
        glBindTexture(GL_TEXTURE_2D, lut_);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_BGRA, GL_UNSIGNED_BYTE, px);
    }
    uint32_t sw = 1280, sh = 720;
    host_->ScreenSize(sw, sh);
    glBindFramebuffer(GL_FRAMEBUFFER, host_->ScreenFramebuffer());
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, GLsizei(sw), GLsizei(sh));
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    if (t) PresentFrame(*t, sw, sh);
    bound_rt_ = bound_ds_ = nullptr;
    host_->Presented(uint32_t(frame_draws_));
    cache_.Forget();  // the host may have drawn too
    perf_.present += Ms(t0);
    // GLGPUTIME=1 (test builds): the GPU's time a frame. Not on the Switch: there, checking a query's result makes
    // Mesa's nouveau driver kick the GPU's command buffer in the middle of the frame
    static const bool gpu_time = std::getenv("GLGPUTIME") != nullptr;
    if (gpu_time) GpuTimer();
    auto ts = Clock::now();
    host_->Swap();
    perf_.swap += Ms(ts);
    // a stutter: a frame much longer than the game's pace (blanks_ 60ths of a second) and than the frames around it
    double frame_ms = Ms(frame_end_);
    double pace = 16.667 * std::max<uint32_t>(blanks_, 1);
    if (frame_ > 2 && frame_ms > std::max(pace * 1.5 + 10.0, frame_avg_ * 1.8)) LogHitch(frame_ms);
    frame_avg_ += (std::min(frame_ms, 250.0) - frame_avg_) * 0.1;
    // the shader list: more while the game draws little (logos, menus, loading)
    Warm(frame_draws_ < 64 ? 12.0 : 2.0);
    shader_list_.Flush();
    frame_++;
    frame_draws_ = 0;
    ReleaseOldTextures();
    LogPerf();
    ApplyPicture();
    frame_perf_ = perf_;
    frame_end_ = Clock::now();
}

// The GPU's time for a frame, for the perf lines (GLGPUTIME=1): a GL_TIME_ELAPSED query from one swap to the next.
// Its result is read once the GPU has it, a few frames on, never waited for. It counts the GPU's waits for the CPU's commands too:
// near the whole frame's time, the GPU is the one holding the frame rate back, else the CPU is.
void GlBackend::GpuTimer() {
    if (!gpu_q_[0]) glGenQueries(kGpuQueries, gpu_q_);
    if (gpu_q_at_ >= 0) {
        glEndQuery(GL_TIME_ELAPSED);
        gpu_q_live_[gpu_q_at_] = true;
    }
    for (int i = 0; i < kGpuQueries; i++) {
        if (!gpu_q_live_[i] || i == gpu_q_at_) continue;
        GLuint ready = 0;
        glGetQueryObjectuiv(gpu_q_[i], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) continue;
        GLuint ns = 0;
        glGetQueryObjectuiv(gpu_q_[i], GL_QUERY_RESULT, &ns);
        gpu_q_live_[i] = false;
        perf_.gpu += double(ns) / 1e6;
        perf_.gpu_frames++;
    }
    // the next query, unless its last result is still on its way (this frame then goes unmeasured)
    int next = (gpu_q_at_ + 1) % kGpuQueries;
    if (gpu_q_live_[next]) {
        gpu_q_at_ = -1;
        return;
    }
    glBeginQuery(GL_TIME_ELAPSED, gpu_q_[next]);
    gpu_q_at_ = next;
}

// 4:3 at the screen's height (its sides black, the picture blurred or a web), or the game's 16:9 picture across it
void GlBackend::PresentFrame(Target& t, uint32_t sw, uint32_t sh) {
    // letterboxed, the 16:9 picture goes in a 4:3 one
    float aspect = pic_.wide && !pic_.letterbox ? 16.0f / 9.0f : 4.0f / 3.0f;
    float vw = std::min(float(sw), sh * aspect), vh = vw / aspect;
    cache_.Forget();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, lut_);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, 0);
    if (vw < float(sw) && pic_.sides != Picture::Sides::Black && sides_) {
        bool blur = pic_.sides == Picture::Sides::Blur;
        float mode = blur                                      ? 1.0f
                     : pic_.sides == Picture::Sides::Suit      ? 3.0f
                     : pic_.sides == Picture::Sides::Tv        ? 4.0f
                     : pic_.sides == Picture::Sides::Tv2000    ? 5.0f
                     : pic_.sides == Picture::Sides::Comic     ? 6.0f
                     : pic_.sides == Picture::Sides::Skyline   ? 7.0f
                     : pic_.sides == Picture::Sides::Newspaper ? 8.0f
                     : pic_.sides == Picture::Sides::Interface ? 9.0f
                                                               : 2.0f;
        float lod = 0;
        if (blur) {
            // the frame with its mipmaps, for a small level of it
            uint32_t levels = 1;
            while ((std::max(t.w, t.h) >> levels) > 0) levels++;
            if (!sides_tex_ || sides_w_ != t.w || sides_h_ != t.h) {
                if (sides_tex_) glDeleteTextures(1, &sides_tex_);
                glGenTextures(1, &sides_tex_);
                glBindTexture(GL_TEXTURE_2D, sides_tex_);
                glTexStorage2D(GL_TEXTURE_2D, GLsizei(levels), GL_RGBA8, GLsizei(t.w), GLsizei(t.h));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                sides_w_ = t.w;
                sides_h_ = t.h;
            }
            glCopyImageSubData(t.tex, GL_TEXTURE_2D, 0, 0, 0, 0, sides_tex_, GL_TEXTURE_2D, 0, 0, 0, 0, GLsizei(t.w), GLsizei(t.h), 1);
            glBindTexture(GL_TEXTURE_2D, sides_tex_);
            glGenerateMipmap(GL_TEXTURE_2D);
            lod = std::max(0.0f, std::log2(float(t.h) / 22.0f));
        }
        // only the bars beside the picture are drawn; the web, the same every frame, is drawn once and copied
        GLint bar = GLint((float(sw) - vw) / 2) + 1;
        auto sides = [&]() {
            glViewport(0, 0, GLsizei(sw), GLsizei(sh));
            glUseProgram(sides_);
            glUniform4f(sides_opts_, mode, lod, (float(sw) / float(sh)) / aspect, gamma_ ? 1.0f : 0.0f);
            glUniform4f(sides_screen_, float(sw), float(sh), 0.0f, 0.0f);
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, 0, bar, GLsizei(sh));
            FullScreen(sides_);
            glScissor(GLint(sw) - bar, 0, bar, GLsizei(sh));
            FullScreen(sides_);
            glDisable(GL_SCISSOR_TEST);
        };
        if (blur) {
            sides();
        } else {
            if (!web_tex_ || web_w_ != sw || web_h_ != sh || web_mode_ != mode) {
                if (!web_tex_) glGenTextures(1, &web_tex_);
                if (!web_fbo_) glGenFramebuffers(1, &web_fbo_);
                glBindTexture(GL_TEXTURE_2D, web_tex_);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(sw), GLsizei(sh), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
                glBindFramebuffer(GL_FRAMEBUFFER, web_fbo_);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, web_tex_, 0);
                sides();
                web_w_ = sw;
                web_h_ = sh;
                web_mode_ = mode;
            }
            // to the host's screen (the Switch's is 0, the PC test build's a framebuffer of its own)
            const GLuint screen = host_->ScreenFramebuffer();
            glBindFramebuffer(GL_READ_FRAMEBUFFER, web_fbo_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, screen);
            glBlitFramebuffer(0, 0, bar, GLint(sh), 0, 0, bar, GLint(sh), GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBlitFramebuffer(GLint(sw) - bar, 0, GLint(sw), GLint(sh), GLint(sw) - bar, 0, GLint(sw), GLint(sh), GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_FRAMEBUFFER, screen);
        }
    }
    // letterboxed: the 16:9 picture across the 4:3 one's width, this share of its height
    const float band = pic_.wide && pic_.letterbox ? 0.75f : 0.0f;
    // the filter: a box when the frame is drawn smaller, Catmull-Rom when bigger and sharp, else bilinear
    float ratio = float(t.h) / (band > 0 ? vh * band : vh);
    float filter = ratio > 1.01f ? 1.0f : (pic_.sharp_movies && ratio < 0.99f) ? 2.0f : 0.0f;
    float taps = std::ceil(ratio - 0.01f);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glViewport(GLint((float(sw) - vw) / 2), GLint((float(sh) - vh) / 2), GLsizei(vw), GLsizei(vh));
    // the TV sides: the picture as on its tube, the scanlines every 3 screen pixels at 720 rows (about one per two of
    // the game's lines), 4 at 1080. With the CRT filter or the tube, the CRT program; else the plain one
    bool tube = vw < float(sw) && (pic_.sides == Picture::Sides::Tv || pic_.sides == Picture::Sides::Tv2000) && sides_;
    float tube_kind = pic_.sides == Picture::Sides::Tv2000 ? 2.0f : 1.0f;
    uint32_t crt = std::min<uint32_t>(pic_.crt, 2), photo = pic_.filter;
    if ((tube || crt || photo) && present_crt_prog_) {
        glUseProgram(present_crt_prog_);
        glUniform4f(crt_opts_, gamma_ ? 1.0f : 0.0f, filter, taps, tube ? tube_kind : 0.0f);
        glUniform4f(crt_step_, 1.0f / vw, 1.0f / vh, std::max(2.0f, std::floor(vh / 240.0f)), 0.0f);
        glUniform4f(crt_crt_, float(crt), float(photo), band, 0.0f);
        FullScreen(present_crt_prog_);
        return;
    }
    glUseProgram(present_);
    glUniform4f(present_opts_, gamma_ ? 1.0f : 0.0f, filter, taps, 0.0f);
    glUniform4f(present_step_, 1.0f / vw, 1.0f / vh, 0.0f, band);
    FullScreen(present_);
}

// the host's picture: a new render scale makes every target again at it, its contents drawn over
void GlBackend::ApplyPicture() {
    pic_ = host_->GetPicture();
    if (uint8_t f = g_photo_filter.load(std::memory_order_relaxed)) pic_.filter = f;
    uint32_t height = pic_.height ? pic_.height : guest_h_;
    if (!max_texture_) glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_);  // once: this runs every frame
    height = std::clamp<uint32_t>(height, guest_h_, uint32_t(std::max<GLint>(max_texture_, 4096)) * guest_h_ / 4096);
    float sy = float(height) / float(guest_h_), sx = sy;
    // the 16:9 picture drawn bigger: as many pixels across as a 16:9 screen of that height
    if (pic_.wide && height != guest_h_) sx = std::round(float(height) * 16.0f / 9.0f) / float(guest_w_);
    if (sx == sx_ && sy == sy_) return;
    sx_ = sx;
    sy_ = sy;
    LOGI("gl: render scale %.3f x %.3f (%ux%u for the %ux%u frame)", sx_, sy_, ScaledSize(guest_w_, sx_), ScaledSize(guest_h_, sy_),
         guest_w_, guest_h_);
    cache_.Forget();
    for (auto& [key, t] : targets_) Rescale(t);
    glPointSize(std::max(1.0f, std::round(std::max(sx_, sy_))));  // a point covers its console pixel
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    bound_rt_ = bound_ds_ = nullptr;
}

// a target made again at the render scale, its pixels (or depth and stencil) drawn over from the old one
void GlBackend::Rescale(Target& t) {
    uint32_t w = HostW(t.gw, t.gh), h = HostH(t.gw, t.gh);
    if (w == t.w && h == t.h) return;
    GLuint old = t.tex;
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    if (t.depth) glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, GLsizei(w), GLsizei(h), 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
    else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    GLuint fb[2];
    glGenFramebuffers(2, fb);
    GLenum at = t.depth ? GL_DEPTH_STENCIL_ATTACHMENT : GL_COLOR_ATTACHMENT0;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, at, GL_TEXTURE_2D, old, 0);
    glReadBuffer(t.depth ? GL_NONE : GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, at, GL_TEXTURE_2D, t.tex, 0);
    glDrawBuffer(t.depth ? GL_NONE : GL_COLOR_ATTACHMENT0);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, GLint(t.w), GLint(t.h), 0, 0, GLint(w), GLint(h),
                      t.depth ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : GL_COLOR_BUFFER_BIT, t.depth ? GL_NEAREST : GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(2, fb);
    for (auto f = fbos_.begin(); f != fbos_.end();) {
        if (f->first.first == old || f->first.second == old) {
            glDeleteFramebuffers(1, &f->second);
            f = fbos_.erase(f);
        } else {
            ++f;
        }
    }
    glDeleteTextures(1, &old);
    // the copies made at the old size go, made again when next needed
    if (t.fb) glDeleteTextures(1, &t.fb);
    t.fb = 0;
    if (t.zcolour) glDeleteTextures(1, &t.zcolour);
    if (t.zcolour_fbo) glDeleteFramebuffers(1, &t.zcolour_fbo);
    t.zcolour = t.zcolour_fbo = 0;
    t.zcolour_writes = ~0ull;
    t.w = w;
    t.h = h;
}

// the scratch texture at w x h (made again at another size) and its framebuffer
GLuint GlBackend::Scratch(uint32_t w, uint32_t h) {
    if (!scratch_tex_ || scratch_w_ != w || scratch_h_ != h) {
        if (scratch_tex_) glDeleteTextures(1, &scratch_tex_);
        if (!scratch_fbo_) glGenFramebuffers(1, &scratch_fbo_);
        glGenTextures(1, &scratch_tex_);
        glBindTexture(GL_TEXTURE_2D, scratch_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, scratch_fbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, scratch_tex_, 0);
        scratch_w_ = w;
        scratch_h_ = h;
    }
    return scratch_fbo_;
}

}  // namespace

std::unique_ptr<Backend> CreateBackend(Host* host) { return std::make_unique<GlBackend>(host); }

// DrawImage's and DrawOverlay's objects, made in the context current at their first call (ForgetScreenObjects)
namespace screen_objects {
GLuint image_program = 0, image_tex = 0, image_vao = 0;
GLint image_opts = -1;
uint32_t image_w = 0, image_h = 0;
GLuint overlay_program = 0, overlay_vao = 0, overlay_tex[kOverlaySlots] = {};
GLint overlay_opts = -1;
uint32_t overlay_w[kOverlaySlots] = {}, overlay_h[kOverlaySlots] = {};
}  // namespace screen_objects

void ForgetScreenObjects() {
    using namespace screen_objects;
    image_program = image_tex = image_vao = 0;
    image_opts = -1;
    image_w = image_h = 0;
    overlay_program = overlay_vao = 0;
    for (int i = 0; i < kOverlaySlots; ++i) overlay_tex[i] = overlay_w[i] = overlay_h[i] = 0;
    overlay_opts = -1;
}

void DrawImage(const uint32_t* rgba, uint32_t w, uint32_t h, uint32_t screen_w, uint32_t screen_h, bool upload) {
    GLuint &program = screen_objects::image_program, &tex = screen_objects::image_tex, &vao = screen_objects::image_vao;
    GLint& opts = screen_objects::image_opts;
    uint32_t &tw = screen_objects::image_w, &th = screen_objects::image_h;
    if (!program) {
        program = Link(Compile(GL_VERTEX_SHADER, glsl::kFullScreenVertex), Compile(GL_FRAGMENT_SHADER, kBlitFragment));
        if (!program) return;
        opts = glGetUniformLocation(program, "opts");
        glGenTextures(1, &tex);
        glGenVertexArrays(1, &vao);
    }
    GLint old_vao = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glBindSampler(0, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (w != tw || h != th) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        tw = w;
        th = h;
    } else if (upload) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GLsizei(w), GLsizei(h), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, GLsizei(screen_w), GLsizei(screen_h));
    glUseProgram(program);
    glUniform4f(opts, 0.0f, 0.0f, 1.0f, 0.0f);  // rows flipped onto the window
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(GLuint(old_vao));
}

void DrawOverlay(int slot, const uint32_t* rgba, uint32_t w, uint32_t h, int x, int y, uint32_t screen_w,
                 uint32_t screen_h, bool upload) {
    GLuint &program = screen_objects::overlay_program, &vao = screen_objects::overlay_vao;
    GLuint(&tex)[kOverlaySlots] = screen_objects::overlay_tex;
    GLint& opts = screen_objects::overlay_opts;
    uint32_t(&tw)[kOverlaySlots] = screen_objects::overlay_w;
    uint32_t(&th)[kOverlaySlots] = screen_objects::overlay_h;
    if (slot < 0 || slot >= kOverlaySlots || !w || !h) return;
    if (!program) {
        program = Link(Compile(GL_VERTEX_SHADER, glsl::kFullScreenVertex), Compile(GL_FRAGMENT_SHADER, kBlitFragment));
        if (!program) return;
        opts = glGetUniformLocation(program, "opts");
        glGenTextures(4, tex);
        glGenVertexArrays(1, &vao);
    }
    GLint old_vao = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex[slot]);
    glBindSampler(0, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (w != tw[slot] || h != th[slot]) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        tw[slot] = w;
        th[slot] = h;
    } else if (upload) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GLsizei(w), GLsizei(h), GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(GLint(x), GLint(int(screen_h) - y - int(h)), GLsizei(w), GLsizei(h));
    glUseProgram(program);
    glUniform4f(opts, 0.0f, 1.0f, 1.0f, 0.0f);  // its alpha kept, rows flipped onto the window
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glBindVertexArray(GLuint(old_vao));
}

}  // namespace glr
