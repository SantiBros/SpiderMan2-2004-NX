// OpenGL on deko3d (gl/dk_gl.h): the subset gl/gl_backend.cpp and switch/screen.cpp call, with GL's meaning.
//
// GL runs every call in order; deko3d records commands and the GPU runs them later. So:
// - every call is recorded into one command buffer, submitted (with a fence) when the renderer waits for the GPU
//   (glFinish, glClientWaitSync, glReadPixels, a query's result) and at each swap; memory a GL object let go of is
//   freed once the GPU is past the commands that used it;
// - texture uploads go through a staging buffer and a copy recorded in order, so draws before an upload still see the
//   old texels; a texture's storage made again (a new size or format) is a new image, the old one freed later;
// - the device is made with GL's conventions (depth -1 to 1, the origin at the lower left, y up): rows, viewports,
//   scissors and blits mean what they mean in GL, and the swapchain shows the window's framebuffer the right way up;
// - the copy and 2D engines run beside the 3D one: a barrier sits between a draw and a copy or blit that depend on
//   each other, and between rendering into an image and sampling it;
// - CPU writes into GPU memory are seen by the GPU from the next submission (deko3d invalidates the GPU's caches
//   there), and the renderer only writes its persistently mapped rings where its fences say the GPU is done;
// - the programs' GLSL is made fit for UAM (gl/dk_glsl.cpp) and compiled to DKSH on the console, kept in a cache file.
#include "gl/dk_gl.h"

#include <switch.h>
#include <deko3d.h>
#include <libuam/libuam.h>

#include <GL/glcorearb.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/log.h"
#include "gl/dk_glsl.h"

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif

namespace dkgl {

namespace {

constexpr uint32_t kWidth = 1280, kHeight = 720, kSwapImages = 3;
constexpr uint32_t kImageDescs = 8192, kSamplerDescs = 2048;
constexpr uint32_t kCmdChunk = 512u << 10;
constexpr uint32_t kUnits = 16, kAttribs = 16, kUboBindings = 16;

uint64_t Hash64(const void* p, size_t n, uint64_t h = 0xCBF29CE484222325ull) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3ull;
    return h;
}

uint32_t AlignUp(uint32_t v, uint32_t a) { return (v + a - 1) / a * a; }

// ------------------------------------------------------------------------------------------------ GPU memory

struct Block {
    DkMemBlock mb = nullptr;
    uint32_t size = 0;
    uint8_t* cpu = nullptr;
    DkGpuAddr gpu = 0;
    bool dedicated = false;
    std::map<uint32_t, uint32_t> free;  // offset -> size
};

struct Alloc {
    Block* b = nullptr;
    uint32_t off = 0, size = 0;
    explicit operator bool() const { return b != nullptr; }
    uint8_t* Cpu() const { return b && b->cpu ? b->cpu + off : nullptr; }
    DkGpuAddr Gpu() const { return b ? b->gpu + off : DK_GPU_ADDR_INVALID; }
};

// Memory of one kind (CPU access, images, shader code): blocks of a few MB cut into pieces, a big piece a block of
// its own.
class Heap {
public:
    void Init(DkDevice dev, uint32_t flags, uint32_t block, uint32_t tail, const char* name) {
        dev_ = dev;
        flags_ = flags;
        block_ = block;
        tail_ = tail;
        name_ = name;
    }
    Alloc Get(uint32_t size, uint32_t align) {
        size = std::max<uint32_t>(size, 1);
        align = std::max<uint32_t>(align, 1);
        if (size + align > block_ / 2) {
            Block* b = NewBlock(AlignUp(size + align + tail_, DK_MEMBLOCK_ALIGNMENT), true);
            if (!b) return {};
            uint32_t start = uint32_t(AlignUp64(b->gpu, align) - b->gpu);
            return {b, start, size};
        }
        for (auto& bp : blocks_)
            if (!bp->dedicated)
                if (Alloc a = Carve(*bp, size, align)) return a;
        Block* b = NewBlock(block_, false);
        if (!b) return {};
        b->free[0] = block_ - tail_;
        return Carve(*b, size, align);
    }
    void Put(const Alloc& a) {
        if (!a.b) return;
        if (a.b->dedicated) {
            for (size_t i = 0; i < blocks_.size(); i++)
                if (blocks_[i].get() == a.b) {
                    dkMemBlockDestroy(a.b->mb);
                    total_ -= a.b->size;
                    blocks_.erase(blocks_.begin() + long(i));
                    return;
                }
            return;
        }
        auto& f = a.b->free;
        uint32_t off = a.off, size = a.size;
        auto next = f.lower_bound(off);
        if (next != f.end() && next->first == off + size) {
            size += next->second;
            next = f.erase(next);
        }
        if (next != f.begin()) {
            auto prev = std::prev(next);
            if (prev->first + prev->second == off) {
                prev->second += size;
                return;
            }
        }
        f[off] = size;
    }
    uint64_t Total() const { return total_; }

private:
    static uint64_t AlignUp64(uint64_t v, uint64_t a) { return (v + a - 1) / a * a; }
    static Alloc Carve(Block& b, uint32_t size, uint32_t align) {
        for (auto it = b.free.begin(); it != b.free.end(); ++it) {
            uint32_t start = uint32_t(AlignUp64(b.gpu + it->first, align) - b.gpu);
            uint32_t end = it->first + it->second;
            if (start + uint64_t(size) > end) continue;
            uint32_t off0 = it->first;
            b.free.erase(it);
            if (start > off0) b.free[off0] = start - off0;
            if (end > start + size) b.free[start + size] = end - (start + size);
            return {&b, start, size};
        }
        return {};
    }
    Block* NewBlock(uint32_t size, bool dedicated) {
        DkMemBlockMaker m;
        dkMemBlockMakerDefaults(&m, dev_, size);
        m.flags = flags_;
        DkMemBlock mb = dkMemBlockCreate(&m);
        if (!mb) {
            LOGE("deko3d: no memory for %s (%u KB, %llu MB in use)", name_, size >> 10, (unsigned long long)(total_ >> 20));
            return nullptr;
        }
        auto b = std::make_unique<Block>();
        b->mb = mb;
        b->size = size;
        b->cpu = (flags_ & DkMemBlockFlags_CpuAccessMask) ? static_cast<uint8_t*>(dkMemBlockGetCpuAddr(mb)) : nullptr;
        b->gpu = dkMemBlockGetGpuAddr(mb);
        b->dedicated = dedicated;
        total_ += size;
        blocks_.push_back(std::move(b));
        return blocks_.back().get();
    }
    DkDevice dev_ = nullptr;
    uint32_t flags_ = 0, block_ = 0, tail_ = 0;
    const char* name_ = "";
    uint64_t total_ = 0;
    std::vector<std::unique_ptr<Block>> blocks_;
};

// ------------------------------------------------------------------------------------------------ GL objects

struct Fmt {
    DkImageFormat dk = DkImageFormat_BGRA8_Unorm;
    uint32_t bpp = 4;  // bytes a pixel, or a 4x4 block when compressed
    bool compressed = false, depth = false, stencil = false;
};

struct SamplerParams {
    GLenum min = GL_NEAREST_MIPMAP_LINEAR, mag = GL_LINEAR, ws = GL_REPEAT, wt = GL_REPEAT, wr = GL_REPEAT;
    float lod_min = -1000.0f, lod_max = 1000.0f, bias = 0.0f, aniso = 1.0f;
    float border[4] = {0, 0, 0, 0};
    GLenum cmode = GL_NONE, cfunc = GL_LEQUAL;
};

// a texture's image on the GPU
struct Storage {
    DkImageLayout layout{};
    DkImage image{};
    Alloc mem;
    Fmt fmt;
    DkImageType type = DkImageType_2D;
    uint32_t w = 1, h = 1, d = 1, levels = 1;
    bool present = false;          // a swapchain image: its memory is the swapchain's
    uint64_t render_epoch = 0;     // the barrier epoch it was last rendered into
    uint64_t use_epoch = 0;        // ... last used at all (rendered, sampled, copied)
    struct Desc {
        uint32_t base, count, id;
    };
    std::vector<Desc> descs;  // image descriptors made for it, by levels
    ~Storage();
};

struct Texture {
    GLenum target = 0;
    std::shared_ptr<Storage> st;
    GLint base_level = 0, max_level = 1000;
    bool max_set = false;
    SamplerParams p;
};

struct Buffer {
    Alloc mem;
    uint32_t size = 0;
    uint64_t used = 0;  // the batch that last used it
};

struct Framebuffer {
    GLuint color = 0, depth = 0;  // textures
    GLint color_level = 0, depth_level = 0;
    GLenum draw = GL_COLOR_ATTACHMENT0, read = GL_COLOR_ATTACHMENT0;
};

struct VertexArray {
    struct Attrib {
        bool on = false;
        GLint size = 4;
        GLenum type = GL_FLOAT;
        bool norm = false, integer = false;
        GLuint rel = 0, binding = 0;
    } a[kAttribs];
    struct Binding {
        GLuint buf = 0;
        GLintptr off = 0;
        GLsizei stride = 0;
    } b[kAttribs];
    GLuint element = 0;
    VertexArray() {
        for (GLuint i = 0; i < kAttribs; i++) a[i].binding = i;
    }
};

struct Shader {
    GLenum type = 0;
    std::string src;
};

struct Program {
    GLuint vs = 0, fs = 0;
    bool linked = false;
    std::string log;
    dkglsl::Program meta;
    DkShader shaders[2]{};
    Alloc code[2];
    std::vector<uint8_t> control[2];
    Alloc loose;                      // its loose uniforms' block
    std::vector<uint8_t> loose_data;  // what glUniform* set
    bool loose_dirty = true;
    ~Program();
};

struct Query {
    Alloc mem;  // two 16 byte reports: at the start and at the end
    GLenum target = 0;
    uint64_t serial = 0;  // the batch its end is in
};

struct Sync {
    uint64_t serial = 0;
};

// ------------------------------------------------------------------------------------------------ the context

struct Context {
    DkDevice dev = nullptr;
    DkQueue queue = nullptr;
    DkCmdBuf cmd = nullptr;
    DkSwapchain swapchain = nullptr;
    Heap buffers, images, code, staging, readback, cmdmem;
    std::vector<Alloc> cmd_chunks;  // the command buffer's memory since the last submission
    bool recorded = false;          // commands since the last submission

    // batches: the one being recorded is `serial`, those up to `done` have finished on the GPU
    uint64_t serial = 1, done = 0;
    struct Batch {
        DkFence fence;
        uint64_t serial;
    };
    std::deque<Batch> inflight;
    std::deque<std::pair<uint64_t, std::function<void()>>> garbage;

    // barriers: epochs advance at each one that orders work
    uint64_t epoch = 1;
    bool pending_render = false, pending_transfer = false, new_descs = false, new_code = false;

    // descriptors
    Alloc descs;
    DkImageDescriptor* image_descs = nullptr;
    DkSamplerDescriptor* sampler_descs = nullptr;
    std::vector<uint32_t> free_image_descs;
    std::unordered_map<uint64_t, uint32_t> sampler_ids;
    uint32_t next_sampler = 0, sampler_generation = 0;
    std::shared_ptr<Storage> null_texture;  // what an unbound or empty texture reads: (0, 0, 0, 1) as in GL

    // the swapchain's images, as the window's framebuffer
    std::shared_ptr<Storage> swap[kSwapImages];
    Alloc swap_mem;
    int slot = -1;  // acquired for this frame

    // GL objects
    GLuint next_name = 1;
    std::unordered_map<GLuint, Texture> textures;
    std::unordered_map<GLuint, Buffer> buffers_gl;
    std::unordered_map<GLuint, Framebuffer> framebuffers;
    std::unordered_map<GLuint, VertexArray> vaos;
    std::unordered_map<GLuint, SamplerParams> samplers;
    std::unordered_map<GLuint, Shader> shaders;
    std::unordered_map<GLuint, std::unique_ptr<Program>> programs;
    std::unordered_map<GLuint, Query> queries;
    VertexArray default_vao;

    // GL state
    GLuint program = 0, vao = 0, fb_draw = 0, fb_read = 0, array_buffer = 0, uniform_buffer = 0, pixel_pack = 0;
    struct Ubo {
        GLuint buf = 0;
        GLintptr off = 0;
        GLsizeiptr size = 0;
    } ubo[kUboBindings];
    struct Unit {
        GLuint tex2d = 0, cube = 0, tex3d = 0, sampler = 0;
    } units[kUnits];
    GLuint active = 0;
    bool blend = false, depth_test = false, stencil_test = false, cull = false, scissor_test = false;
    bool poffset_fill = false, depth_clamp = false, discard = false;
    GLenum bsrc_rgb = GL_ONE, bdst_rgb = GL_ZERO, bsrc_a = GL_ONE, bdst_a = GL_ZERO, beq_rgb = GL_FUNC_ADD, beq_a = GL_FUNC_ADD;
    float bcolor[4] = {0, 0, 0, 0};
    bool cmask[4] = {true, true, true, true};
    GLenum dfunc = GL_LESS;
    bool dmask = true;
    GLenum sfunc = GL_ALWAYS;
    GLint sref = 0;
    GLuint sfmask = 0xFF, swmask = 0xFF;
    GLenum sfail = GL_KEEP, szfail = GL_KEEP, spass = GL_KEEP;
    float pfactor = 0, punits = 0;
    GLenum front_face = GL_CCW, cull_face = GL_BACK, poly = GL_FILL;
    GLint vp[4] = {0, 0, GLint(kWidth), GLint(kHeight)}, sc[4] = {0, 0, GLint(kWidth), GLint(kHeight)};
    float clear_color[4] = {0, 0, 0, 0};
    float clear_depth = 1.0f;
    GLint clear_stencil = 0;
    float point_size = 1.0f, line_width = 1.0f;
    GLint unpack_row = 0, unpack_align = 4, pack_row = 0, pack_align = 4;
    float attrib_value[kAttribs][4];

    // what the next draw has to send to the GPU again
    enum : uint32_t {
        kDirtyTargets = 1 << 0,
        kDirtyShaders = 1 << 1,
        kDirtyRaster = 1 << 2,
        kDirtyColor = 1 << 3,
        kDirtyBlend = 1 << 4,
        kDirtyDepth = 1 << 5,
        kDirtyStencilRef = 1 << 6,
        kDirtyViewport = 1 << 7,
        kDirtyScissor = 1 << 8,
        kDirtyVertex = 1 << 9,
        kDirtyUbo = 1 << 10,
        kDirtyTextures = 1 << 11,
        kDirtyBlendConst = 1 << 12,
        kDirtyDepthBias = 1 << 13,
        kDirtyPointSize = 1 << 14,
        kDirtyDescSets = 1 << 15,
        kDirtyAll = 0xFFFFFFFF,
    };
    uint32_t dirty = kDirtyAll;
    uint64_t bound_targets_key = 0;  // the render targets last bound
    bool targets_have_color = false, targets_have_depth = false;

    // the compiled programs kept between runs
    std::string cache_path;
    bool cache_loaded = false;
    std::unordered_map<uint64_t, std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> cache;
    std::string cache_out;
    uint64_t cache_flushed_at = 0;
    uint64_t compiled = 0, cached = 0;

    bool failed = false;
    std::string strings_ext[2] = {"GL_ARB_buffer_storage", "GL_EXT_texture_filter_anisotropic"};
};

Context* g = nullptr;

void Defer(std::function<void()> f) { g->garbage.emplace_back(g->serial, std::move(f)); }

Storage::~Storage() {
    if (!g) return;
    std::vector<uint32_t> ids;
    for (const Desc& d : descs) ids.push_back(d.id);
    Alloc m = present ? Alloc{} : mem;
    Defer([m, ids] {
        if (m) g->images.Put(m);
        for (uint32_t id : ids) g->free_image_descs.push_back(id);
    });
}

Program::~Program() {
    if (!g) return;
    Alloc c0 = code[0], c1 = code[1], l = loose;
    Defer([c0, c1, l] {
        g->code.Put(c0);
        g->code.Put(c1);
        g->buffers.Put(l);
    });
}

// ------------------------------------------------------------------------------------------------ batches

void Poll() {
    while (!g->inflight.empty() && dkFenceWait(&g->inflight.front().fence, 0) == DkResult_Success) {
        g->done = g->inflight.front().serial;
        g->inflight.pop_front();
    }
    while (!g->garbage.empty() && g->garbage.front().first <= g->done) {
        auto f = std::move(g->garbage.front().second);
        g->garbage.pop_front();
        f();
    }
}

void AddCmdMemory(void*, DkCmdBuf cmd, size_t min) {
    uint32_t size = AlignUp(std::max<uint32_t>(kCmdChunk, uint32_t(min)), DK_CMDMEM_ALIGNMENT);
    Alloc a = g->cmdmem.Get(size, 0x100);
    if (!a) {
        LOGE("deko3d: no memory for commands");
        return;
    }
    dkCmdBufAddMemory(cmd, a.b->mb, a.off, a.size);
    g->cmd_chunks.push_back(a);
}

// the queue in its error state (a GPU fault, a rejected command list): deko3d's release build ends the program at the
// next submit, flush, image acquired or presented on it, before anything reaches the log. None is made from here on;
// the screen goes to OpenGL (switch/screen.cpp) and the next starts too, until deko3d is chosen again
bool Broken() {
    if (!g->queue || !dkQueueIsInErrorState(g->queue)) return false;
    if (!g->failed) {
        g->failed = true;
        LOGE("deko3d: the GPU reported an error: nothing more goes to it");
        logx::Sync();
    }
    return true;
}

// the commands so far to the GPU, with a fence; a new command buffer after them
void Submit() {
    if (!g->recorded) return;
    DkCmdList list = dkCmdBufFinishList(g->cmd);
    Context::Batch b{};  // an empty fence when nothing went: waiting for it ends at once
    b.serial = g->serial;
    if (!Broken()) {
        dkQueueSubmitCommands(g->queue, list);
        dkQueueSignalFence(g->queue, &b.fence, true);
        if (!Broken()) dkQueueFlush(g->queue);
    }
    g->inflight.push_back(b);
    std::vector<Alloc> chunks = std::move(g->cmd_chunks);
    g->cmd_chunks.clear();
    Defer([chunks] {
        for (const Alloc& c : chunks) g->cmdmem.Put(c);
    });
    dkCmdBufClear(g->cmd);
    g->serial++;
    g->recorded = false;
    // the next list starts from nothing it can count on
    g->dirty = Context::kDirtyAll;
    g->bound_targets_key = 0;
    g->pending_render = g->pending_transfer = false;
    g->epoch++;
    Broken();
    Poll();
}

// waits until batch s has finished (submitting it if it is the one being recorded)
void WaitFor(uint64_t s) {
    if (s >= g->serial) Submit();
    while (g->done < s && !g->inflight.empty()) {
        if (dkFenceWait(&g->inflight.front().fence, 2'000'000'000ll) != DkResult_Success) {
            LOGE("deko3d: a batch did not finish in 2 s");
            Broken();
            break;
        }
        Poll();
    }
    Poll();
}

void Idle() {
    Submit();
    dkQueueWaitIdle(g->queue);
    if (!g->inflight.empty()) {
        g->done = g->inflight.back().serial;
        g->inflight.clear();
    }
    Poll();
}

DkCmdBuf Cmd() {
    g->recorded = true;
    return g->cmd;
}

void Barrier(DkBarrier mode, uint32_t inv) {
    if (mode == DkBarrier_Full && g->pending_render) dkCmdBufTiledCacheOp(Cmd(), DkTiledCacheOp_Flush);
    dkCmdBufBarrier(Cmd(), mode, inv);
    if (mode != DkBarrier_None) {
        g->epoch++;
        g->pending_render = false;
        if (mode == DkBarrier_Full) g->pending_transfer = false;
    }
    if (inv & DkInvalidateFlags_Descriptors) g->new_descs = false;
    if (inv & DkInvalidateFlags_Shader) g->new_code = false;
}

// before a copy or blit that reads or writes images the 3D engine or another copy may still be using
void BeforeTransfer() {
    if (g->pending_render || g->pending_transfer) Barrier(DkBarrier_Full, 0);
}

void AfterTransfer(Storage* a, Storage* b = nullptr) {
    g->pending_transfer = true;
    if (a) a->use_epoch = g->epoch;
    if (b) b->use_epoch = g->epoch;
}

// ------------------------------------------------------------------------------------------------ formats

Fmt FormatFor(GLenum internal) {
    Fmt f;
    switch (internal) {
        case GL_DEPTH24_STENCIL8:
        case GL_DEPTH_STENCIL:
            f = {DkImageFormat_Z24S8, 4, false, true, true};
            break;
        case GL_DEPTH_COMPONENT32F:
        case GL_DEPTH_COMPONENT:
            f = {DkImageFormat_ZF32, 4, false, true, false};
            break;
        case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
            f = {DkImageFormat_RGBA_BC1, 8, true, false, false};
            break;
        case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT:
            f = {DkImageFormat_RGBA_BC2, 16, true, false, false};
            break;
        case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
            f = {DkImageFormat_RGBA_BC3, 16, true, false, false};
            break;
        default:  // GL_RGBA8 and anything else: BGRA in memory, as the renderer uploads and reads it
            f = {DkImageFormat_BGRA8_Unorm, 4, false, false, false};
            break;
    }
    return f;
}

uint32_t MipCount(uint32_t w, uint32_t h, uint32_t d) {
    uint32_t m = std::max({w, h, d}), n = 1;
    while (m > 1) m >>= 1, n++;
    return n;
}

uint32_t LevelSize(uint32_t v, uint32_t l) { return std::max<uint32_t>(1, v >> l); }

// ------------------------------------------------------------------------------------------------ storage

std::shared_ptr<Storage> MakeStorage(GLenum target, const Fmt& f, uint32_t w, uint32_t h, uint32_t d, uint32_t levels) {
    auto s = std::make_shared<Storage>();
    s->fmt = f;
    s->w = std::max<uint32_t>(w, 1);
    s->h = std::max<uint32_t>(h, 1);
    s->d = target == GL_TEXTURE_3D ? std::max<uint32_t>(d, 1) : 1;
    s->levels = std::clamp<uint32_t>(levels, 1, MipCount(s->w, s->h, s->d));
    s->type = target == GL_TEXTURE_CUBE_MAP ? DkImageType_Cubemap : target == GL_TEXTURE_3D ? DkImageType_3D : DkImageType_2D;
    DkImageLayoutMaker m;
    dkImageLayoutMakerDefaults(&m, g->dev);
    m.type = s->type;
    m.format = f.dk;
    m.flags = 0;
    if (!f.compressed) m.flags |= DkImageFlags_UsageRender;
    if (s->type != DkImageType_3D) m.flags |= DkImageFlags_Usage2DEngine;
    m.dimensions[0] = s->w;
    m.dimensions[1] = s->h;
    m.dimensions[2] = s->type == DkImageType_3D ? s->d : 1;
    m.mipLevels = s->levels;
    dkImageLayoutInitialize(&s->layout, &m);
    uint64_t size = dkImageLayoutGetSize(&s->layout);
    uint32_t align = dkImageLayoutGetAlignment(&s->layout);
    s->mem = g->images.Get(uint32_t(size), align);
    if (!s->mem) {
        LOGE("deko3d: no memory for a %ux%ux%u image (%llu KB)", s->w, s->h, s->d, (unsigned long long)(size >> 10));
        return nullptr;
    }
    dkImageInitialize(&s->image, &s->layout, s->mem.b->mb, s->mem.off);
    return s;
}

DkImageView View(Storage* s, uint32_t level = 0) {
    DkImageView v;
    dkImageViewDefaults(&v, &s->image);
    v.mipLevelOffset = uint8_t(level);
    if (s->fmt.depth) v.dsSource = DkDsSource_Depth;
    return v;
}

// an image descriptor for the storage's levels base .. base + count - 1, made once
uint32_t ImageDesc(Storage* s, uint32_t base, uint32_t count) {
    base = std::min(base, s->levels - 1);
    count = std::clamp<uint32_t>(count, 1, s->levels - base);
    for (const Storage::Desc& d : s->descs)
        if (d.base == base && d.count == count) return d.id;
    if (g->free_image_descs.empty()) {
        // every descriptor taken: wait for the GPU so freed ones come back
        Idle();
        if (g->free_image_descs.empty()) {
            LOGE("deko3d: out of image descriptors");
            return 0;
        }
    }
    uint32_t id = g->free_image_descs.back();
    g->free_image_descs.pop_back();
    DkImageView v = View(s, base);
    v.mipLevelCount = uint8_t(count);
    dkImageDescriptorInitialize(&g->image_descs[id], &v, false, false);
    s->descs.push_back({base, count, id});
    g->new_descs = true;
    return id;
}

DkWrapMode Wrap(GLenum w) {
    switch (w) {
        case GL_MIRRORED_REPEAT: return DkWrapMode_MirroredRepeat;
        case GL_CLAMP_TO_EDGE: return DkWrapMode_ClampToEdge;
        case GL_CLAMP_TO_BORDER: return DkWrapMode_ClampToBorder;
        default: return DkWrapMode_Repeat;
    }
}

DkCompareOp Compare(GLenum f) {
    if (f >= GL_NEVER && f <= GL_ALWAYS) return DkCompareOp(f - GL_NEVER + 1);
    return DkCompareOp_Always;
}

// a sampler descriptor for these parameters, one per distinct set (they are never written over)
uint32_t SamplerDesc(const SamplerParams& p, uint32_t levels) {
    DkSampler s;
    dkSamplerDefaults(&s);
    auto base = [](GLenum f) { return (f == GL_NEAREST || f == GL_NEAREST_MIPMAP_NEAREST || f == GL_NEAREST_MIPMAP_LINEAR) ? DkFilter_Nearest : DkFilter_Linear; };
    s.minFilter = base(p.min);
    s.magFilter = p.mag == GL_NEAREST ? DkFilter_Nearest : DkFilter_Linear;
    s.mipFilter = (p.min == GL_NEAREST_MIPMAP_NEAREST || p.min == GL_LINEAR_MIPMAP_NEAREST) ? DkMipFilter_Nearest
                  : (p.min == GL_NEAREST_MIPMAP_LINEAR || p.min == GL_LINEAR_MIPMAP_LINEAR)  ? DkMipFilter_Linear
                                                                                              : DkMipFilter_None;
    if (levels <= 1) s.mipFilter = DkMipFilter_None;
    s.wrapMode[0] = Wrap(p.ws);
    s.wrapMode[1] = Wrap(p.wt);
    s.wrapMode[2] = Wrap(p.wr);
    s.lodClampMin = std::clamp(p.lod_min, 0.0f, 15.0f);
    s.lodClampMax = std::clamp(p.lod_max, s.lodClampMin, 15.0f);
    s.lodBias = std::clamp(p.bias, -16.0f, 15.0f);
    s.compareEnable = p.cmode == GL_COMPARE_REF_TO_TEXTURE;
    s.compareOp = Compare(p.cfunc);
    for (int i = 0; i < 4; i++) s.borderColor[i].value_f = p.border[i];
    s.maxAnisotropy = std::clamp(p.aniso, 1.0f, 16.0f);
    uint64_t key = Hash64(&s, sizeof(s));
    auto it = g->sampler_ids.find(key);
    if (it != g->sampler_ids.end()) return it->second;
    if (g->next_sampler >= kSamplerDescs) {
        // full: start over once the GPU is done with the ones in use
        Idle();
        g->sampler_ids.clear();
        g->next_sampler = 0;
        g->sampler_generation++;
        LOGW("deko3d: the sampler descriptors filled up: made again");
    }
    uint32_t id = g->next_sampler++;
    dkSamplerDescriptorInitialize(&g->sampler_descs[id], &s);
    g->sampler_ids[key] = id;
    g->new_descs = true;
    return id;
}

Texture* Bound(GLenum target) {
    Context::Unit& u = g->units[g->active];
    GLuint name = 0;
    switch (target) {
        case GL_TEXTURE_2D: name = u.tex2d; break;
        case GL_TEXTURE_CUBE_MAP: name = u.cube; break;
        case GL_TEXTURE_3D: name = u.tex3d; break;
        default: return nullptr;
    }
    if (!name) return nullptr;
    auto it = g->textures.find(name);
    return it == g->textures.end() ? nullptr : &it->second;
}

// ------------------------------------------------------------------------------------------------ uploads

// rows of client pixels into the staging buffer and a copy into the storage's level, in order with the draws
void Upload(Storage* s, uint32_t level, uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t h, uint32_t d,
            GLenum format, const void* data, size_t compressed_size) {
    if (!s || !data || !w || !h || !d) return;
    const Fmt& f = s->fmt;
    uint32_t row = f.compressed ? (w + 3) / 4 * f.bpp : w * f.bpp;
    uint32_t rows = f.compressed ? (h + 3) / 4 : h;
    size_t bytes = size_t(row) * rows * d;
    if (f.compressed && compressed_size && compressed_size < bytes) bytes = compressed_size;
    Alloc stg = g->staging.Get(uint32_t(bytes), 64);
    if (!stg) return;
    const uint8_t* src = static_cast<const uint8_t*>(data);
    uint8_t* dst = stg.Cpu();
    if (f.compressed) {
        std::memcpy(dst, src, bytes);
    } else {
        // the client's rows: GL_UNPACK_ROW_LENGTH pixels or w, aligned to GL_UNPACK_ALIGNMENT
        uint32_t src_row = (g->unpack_row ? uint32_t(g->unpack_row) : w) * f.bpp;
        src_row = AlignUp(src_row, uint32_t(std::max(1, g->unpack_align)));
        bool swap_rb = format == GL_RGBA && f.dk == DkImageFormat_BGRA8_Unorm;
        for (uint32_t zz = 0; zz < d; zz++)
            for (uint32_t r = 0; r < rows; r++) {
                const uint8_t* sp = src + (size_t(zz) * rows + r) * src_row;
                uint8_t* dp = dst + (size_t(zz) * rows + r) * row;
                if (!swap_rb) {
                    std::memcpy(dp, sp, row);
                } else {
                    for (uint32_t i = 0; i < w; i++) {
                        dp[i * 4 + 0] = sp[i * 4 + 2];
                        dp[i * 4 + 1] = sp[i * 4 + 1];
                        dp[i * 4 + 2] = sp[i * 4 + 0];
                        dp[i * 4 + 3] = sp[i * 4 + 3];
                    }
                }
            }
    }
    // draws or copies of this batch still to read the storage: they go first
    if (s->use_epoch == g->epoch && (g->pending_render || g->pending_transfer)) Barrier(DkBarrier_Full, 0);
    DkImageView v = View(s, level);
    DkImageRect rect{x, y, z, w, h, d};
    DkCopyBuf cb{stg.Gpu(), row, row * rows};
    dkCmdBufCopyBufferToImage(Cmd(), &cb, &v, &rect, 0);
    AfterTransfer(s);
    Defer([stg] { g->staging.Put(stg); });
}

void TexImage(GLenum target, GLint level, GLenum internal, GLsizei w, GLsizei h, GLsizei d, GLenum format,
              const void* data, size_t compressed_size) {
    uint32_t layer = 0;
    GLenum bind = target;
    if (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z) {
        layer = target - GL_TEXTURE_CUBE_MAP_POSITIVE_X;
        bind = GL_TEXTURE_CUBE_MAP;
    }
    Texture* t = Bound(bind);
    if (!t || level < 0 || w <= 0 || h <= 0) return;
    t->target = bind;
    Fmt f = FormatFor(internal);
    uint32_t l = uint32_t(level), uw = uint32_t(w), uh = uint32_t(h), ud = bind == GL_TEXTURE_3D ? uint32_t(std::max(d, 1)) : 1;
    Storage* s = t->st.get();
    bool fits = s && s->fmt.dk == f.dk && l < s->levels && LevelSize(s->w, l) == uw && LevelSize(s->h, l) == uh &&
                LevelSize(s->d, l) == ud;
    if (!fits) {
        uint32_t bw = uw << l, bh = uh << l, bd = bind == GL_TEXTURE_3D ? ud << l : 1;
        // levels: up to GL_TEXTURE_MAX_LEVEL when it was set, the whole chain when data comes, one for a target
        uint32_t levels = t->max_set ? uint32_t(t->max_level) + 1 : data ? MipCount(bw, bh, bd) : 1;
        levels = std::max(levels, l + 1);
        auto ns = MakeStorage(bind, f, bw, bh, bd, levels);
        if (!ns) return;
        // the levels the old storage had (same format and size, fewer levels): copied over
        if (s && s->fmt.dk == f.dk && s->w == bw && s->h == bh && s->d == bd && s->type == ns->type) {
            BeforeTransfer();
            for (uint32_t k = 0; k < std::min(s->levels, ns->levels); k++) {
                if (k == l) continue;
                DkImageView a = View(s, k), b = View(ns.get(), k);
                uint32_t layers = s->type == DkImageType_Cubemap ? 6 : 1;
                DkImageRect r{0, 0, 0, LevelSize(s->w, k), LevelSize(s->h, k), s->type == DkImageType_3D ? LevelSize(s->d, k) : layers};
                dkCmdBufCopyImage(Cmd(), &a, &r, &b, &r, 0);
            }
            AfterTransfer(s, ns.get());
        }
        t->st = ns;
        s = ns.get();
    }
    if (data) Upload(s, l, 0, 0, bind == GL_TEXTURE_3D ? 0 : layer, uw, uh, bind == GL_TEXTURE_3D ? ud : 1, format, data, compressed_size);
}

// ------------------------------------------------------------------------------------------------ programs

uint32_t ParseDksh(const std::vector<uint8_t>& dksh, uint32_t& control, uint32_t& code) {
    if (dksh.size() < 24) return 0;
    uint32_t h[6];
    std::memcpy(h, dksh.data(), sizeof h);
    control = h[2];
    code = h[3];
    if (control + uint64_t(code) > dksh.size()) return 0;
    return 1;
}

bool CompileStage(DkStage stage, const std::string& glsl, std::vector<uint8_t>& out) {
    uam_compiler* c = uam_create_compiler(stage);
    if (!c) return false;
    bool ok = uam_compile_dksh(c, glsl.c_str());
    if (ok) {
        out.resize(uam_get_code_size(c));
        uam_write_code(c, out.data());
    }
    uam_free_compiler(c);
    return ok && !out.empty();
}

bool LoadShader(const std::vector<uint8_t>& dksh, DkShader& sh, Alloc& code, std::vector<uint8_t>& control) {
    uint32_t control_size = 0, code_size = 0;
    if (!ParseDksh(dksh, control_size, code_size)) return false;
    control.assign(dksh.begin(), dksh.begin() + control_size);
    code = g->code.Get(code_size, DK_SHADER_CODE_ALIGNMENT);
    if (!code) return false;
    std::memcpy(code.Cpu(), dksh.data() + control_size, code_size);
    DkShaderMaker m;
    dkShaderMakerDefaults(&m, code.b->mb, code.off);
    m.control = control.data();
    m.programId = 0;
    dkShaderInitialize(&sh, &m);
    g->new_code = true;
    return dkShaderIsValid(&sh);
}

// the cache file: "DKGLCACHE1\n", then for each program its key (8 bytes), the two DKSH sizes (4 bytes each), them
void LoadCache() {
    g->cache_loaded = true;
    if (g->cache_path.empty()) return;
    FILE* f = std::fopen(g->cache_path.c_str(), "rb");
    if (!f) return;
    static const char kHead[] = "DKGLCACHE1\n";
    char head[sizeof kHead - 1];
    size_t programs = 0;
    if (std::fread(head, 1, sizeof head, f) == sizeof head && !std::memcmp(head, kHead, sizeof head)) {
        for (;;) {
            uint64_t key;
            uint32_t n[2];
            if (std::fread(&key, 8, 1, f) != 1 || std::fread(n, 4, 2, f) != 2) break;
            if (n[0] > (4u << 20) || n[1] > (4u << 20)) break;
            std::vector<uint8_t> a(n[0]), b(n[1]);
            if (std::fread(a.data(), 1, n[0], f) != n[0] || std::fread(b.data(), 1, n[1], f) != n[1]) break;
            g->cache[key] = {std::move(a), std::move(b)};
            programs++;
        }
    }
    std::fclose(f);
    LOGI("deko3d: %zu compiled programs from %s", programs, g->cache_path.c_str());
}

void FlushCache(bool now) {
    if (g->cache_out.empty() || g->cache_path.empty()) return;
    uint64_t t = armTicksToNs(armGetSystemTick());
    if (!now && t - g->cache_flushed_at < 1'000'000'000ull) return;
    g->cache_flushed_at = t;
    bool fresh = false;
    FILE* f = std::fopen(g->cache_path.c_str(), "rb");
    if (f) std::fclose(f);
    else fresh = true;
    f = std::fopen(g->cache_path.c_str(), "ab");
    if (!f) return;
    if (fresh) std::fwrite("DKGLCACHE1\n", 1, 11, f);
    std::fwrite(g->cache_out.data(), 1, g->cache_out.size(), f);
    std::fclose(f);
    g->cache_out.clear();
}

void Link(Program& p) {
    p.linked = false;
    p.log.clear();
    auto vs = g->shaders.find(p.vs), fs = g->shaders.find(p.fs);
    if (vs == g->shaders.end() || fs == g->shaders.end()) {
        p.log = "a stage is missing";
        return;
    }
    p.meta = dkglsl::Rewrite(vs->second.src, fs->second.src);
    if (!p.meta.error.empty()) {
        p.log = p.meta.error;
        return;
    }
    if (!g->cache_loaded) LoadCache();
    uint64_t key = Hash64(p.meta.fs.data(), p.meta.fs.size(), Hash64(p.meta.vs.data(), p.meta.vs.size()) ^ 0x6B64676C31ull);
    std::vector<uint8_t> bin[2];
    auto it = g->cache.find(key);
    if (it != g->cache.end()) {
        bin[0] = it->second.first;
        bin[1] = it->second.second;
        g->cached++;
    } else {
        if (!CompileStage(DkStage_Vertex, p.meta.vs, bin[0])) {
            p.log = "the vertex shader did not compile:\n" + p.meta.vs;
            return;
        }
        if (!CompileStage(DkStage_Fragment, p.meta.fs, bin[1])) {
            p.log = "the fragment shader did not compile:\n" + p.meta.fs;
            return;
        }
        g->compiled++;
        g->cache[key] = {bin[0], bin[1]};
        uint32_t n[2] = {uint32_t(bin[0].size()), uint32_t(bin[1].size())};
        g->cache_out.append(reinterpret_cast<const char*>(&key), 8);
        g->cache_out.append(reinterpret_cast<const char*>(n), 8);
        g->cache_out.append(reinterpret_cast<const char*>(bin[0].data()), bin[0].size());
        g->cache_out.append(reinterpret_cast<const char*>(bin[1].data()), bin[1].size());
    }
    for (int i = 0; i < 2; i++) {
        if (p.code[i]) {
            Alloc c = p.code[i];
            Defer([c] { g->code.Put(c); });
            p.code[i] = {};
        }
        if (!LoadShader(bin[i], p.shaders[i], p.code[i], p.control[i])) {
            p.log = "a compiled shader did not load";
            return;
        }
    }
    if (p.meta.loose_size) {
        if (!p.loose) p.loose = g->buffers.Get(std::max<uint32_t>(p.meta.loose_size, 256), DK_UNIFORM_BUF_ALIGNMENT);
        p.loose_data.assign(p.meta.loose_size, 0);
        p.loose_dirty = true;
    }
    p.linked = true;
}

Program* Current() {
    if (!g->program) return nullptr;
    auto it = g->programs.find(g->program);
    return it == g->programs.end() ? nullptr : it->second.get();
}

// ------------------------------------------------------------------------------------------------ draw state

Storage* AttachmentStorage(GLuint tex) {
    if (!tex) return nullptr;
    auto it = g->textures.find(tex);
    return it == g->textures.end() ? nullptr : it->second.st.get();
}

// the swapchain image of this frame, acquired at its first use
Storage* WindowImage() {
    if (g->slot < 0) {
        if (Broken()) return g->swap[0].get();  // drawn into, never shown: nothing goes to the GPU any more
        g->slot = dkQueueAcquireImage(g->queue, g->swapchain);
        if (g->slot < 0 || g->slot >= int(kSwapImages)) g->slot = 0;
    }
    return g->swap[g->slot].get();
}

void DrawTargets(Storage*& color, Storage*& depth) {
    color = depth = nullptr;
    if (!g->fb_draw) {
        color = WindowImage();
        return;
    }
    auto it = g->framebuffers.find(g->fb_draw);
    if (it == g->framebuffers.end()) return;
    if (it->second.draw != GL_NONE) color = AttachmentStorage(it->second.color);
    depth = AttachmentStorage(it->second.depth);
}

void BindTargets() {
    Storage *color, *depth;
    DrawTargets(color, depth);
    uint64_t key = Hash64(&color, sizeof color, Hash64(&depth, sizeof depth));
    if (!(g->dirty & Context::kDirtyTargets) && key == g->bound_targets_key) return;
    DkImageView cv{}, dv{};
    const DkImageView* cvs[1] = {nullptr};
    if (color) {
        cv = View(color);
        cvs[0] = &cv;
    }
    if (depth) dv = View(depth);
    dkCmdBufBindRenderTargets(Cmd(), cvs, color ? 1 : 0, depth ? &dv : nullptr);
    g->bound_targets_key = key;
    g->targets_have_color = color != nullptr;
    g->targets_have_depth = depth != nullptr;
    g->dirty &= ~Context::kDirtyTargets;
    // binding render targets resets the screen scissor: the viewport and scissor go again
    g->dirty |= Context::kDirtyViewport | Context::kDirtyScissor;
}

void MarkRendered() {
    Storage *color, *depth;
    DrawTargets(color, depth);
    if (color) color->render_epoch = color->use_epoch = g->epoch;
    if (depth) depth->render_epoch = depth->use_epoch = g->epoch;
    g->pending_render = true;
}

DkBlendFactor BlendFactor(GLenum f) {
    switch (f) {
        case GL_ZERO: return DkBlendFactor_Zero;
        case GL_ONE: return DkBlendFactor_One;
        case GL_SRC_COLOR: return DkBlendFactor_SrcColor;
        case GL_ONE_MINUS_SRC_COLOR: return DkBlendFactor_InvSrcColor;
        case GL_SRC_ALPHA: return DkBlendFactor_SrcAlpha;
        case GL_ONE_MINUS_SRC_ALPHA: return DkBlendFactor_InvSrcAlpha;
        case GL_DST_ALPHA: return DkBlendFactor_DstAlpha;
        case GL_ONE_MINUS_DST_ALPHA: return DkBlendFactor_InvDstAlpha;
        case GL_DST_COLOR: return DkBlendFactor_DstColor;
        case GL_ONE_MINUS_DST_COLOR: return DkBlendFactor_InvDstColor;
        case GL_SRC_ALPHA_SATURATE: return DkBlendFactor_SrcAlphaSaturate;
        case GL_CONSTANT_COLOR: return DkBlendFactor_ConstColor;
        case GL_ONE_MINUS_CONSTANT_COLOR: return DkBlendFactor_InvConstColor;
        case GL_CONSTANT_ALPHA: return DkBlendFactor_ConstAlpha;
        case GL_ONE_MINUS_CONSTANT_ALPHA: return DkBlendFactor_InvConstAlpha;
        default: return DkBlendFactor_One;
    }
}

DkBlendOp BlendOp(GLenum e) {
    switch (e) {
        case GL_FUNC_SUBTRACT: return DkBlendOp_Sub;
        case GL_FUNC_REVERSE_SUBTRACT: return DkBlendOp_RevSub;
        case GL_MIN: return DkBlendOp_Min;
        case GL_MAX: return DkBlendOp_Max;
        default: return DkBlendOp_Add;
    }
}

DkStencilOp StencilOp(GLenum o) {
    switch (o) {
        case GL_ZERO: return DkStencilOp_Zero;
        case GL_REPLACE: return DkStencilOp_Replace;
        case GL_INCR: return DkStencilOp_Incr;
        case GL_DECR: return DkStencilOp_Decr;
        case GL_INVERT: return DkStencilOp_Invert;
        case GL_INCR_WRAP: return DkStencilOp_IncrWrap;
        case GL_DECR_WRAP: return DkStencilOp_DecrWrap;
        default: return DkStencilOp_Keep;
    }
}

bool AttribFormat(const VertexArray::Attrib& a, DkVtxAttribState& s) {
    s.isBgra = 0;
    int n = std::clamp(a.size, 1, 4);
    if (a.size == GL_BGRA) {
        n = 4;
        s.isBgra = 1;
    }
    static const DkVtxAttribSize k32[] = {DkVtxAttribSize_1x32, DkVtxAttribSize_2x32, DkVtxAttribSize_3x32, DkVtxAttribSize_4x32};
    static const DkVtxAttribSize k16[] = {DkVtxAttribSize_1x16, DkVtxAttribSize_2x16, DkVtxAttribSize_3x16, DkVtxAttribSize_4x16};
    static const DkVtxAttribSize k8[] = {DkVtxAttribSize_1x8, DkVtxAttribSize_2x8, DkVtxAttribSize_3x8, DkVtxAttribSize_4x8};
    switch (a.type) {
        case GL_FLOAT:
            s.size = k32[n - 1];
            s.type = DkVtxAttribType_Float;
            break;
        case GL_INT:
        case GL_UNSIGNED_INT:
            s.size = k32[n - 1];
            s.type = a.integer ? (a.type == GL_INT ? DkVtxAttribType_Sint : DkVtxAttribType_Uint)
                               : (a.type == GL_INT ? DkVtxAttribType_Sscaled : DkVtxAttribType_Uscaled);
            if (a.norm) s.type = a.type == GL_INT ? DkVtxAttribType_Snorm : DkVtxAttribType_Unorm;
            break;
        case GL_HALF_FLOAT:
            s.size = k16[n - 1];
            s.type = DkVtxAttribType_Float;
            break;
        case GL_SHORT:
        case GL_UNSIGNED_SHORT: {
            bool sign = a.type == GL_SHORT;
            s.size = k16[n - 1];
            s.type = a.integer ? (sign ? DkVtxAttribType_Sint : DkVtxAttribType_Uint)
                     : a.norm  ? (sign ? DkVtxAttribType_Snorm : DkVtxAttribType_Unorm)
                               : (sign ? DkVtxAttribType_Sscaled : DkVtxAttribType_Uscaled);
            break;
        }
        case GL_BYTE:
        case GL_UNSIGNED_BYTE: {
            bool sign = a.type == GL_BYTE;
            s.size = k8[n - 1];
            s.type = a.integer ? (sign ? DkVtxAttribType_Sint : DkVtxAttribType_Uint)
                     : a.norm  ? (sign ? DkVtxAttribType_Snorm : DkVtxAttribType_Unorm)
                               : (sign ? DkVtxAttribType_Sscaled : DkVtxAttribType_Uscaled);
            break;
        }
        default:
            return false;
    }
    return true;
}

VertexArray& Vao() {
    if (!g->vao) return g->default_vao;
    auto it = g->vaos.find(g->vao);
    return it == g->vaos.end() ? g->default_vao : it->second;
}

Buffer* BufferObj(GLuint name) {
    if (!name) return nullptr;
    auto it = g->buffers_gl.find(name);
    return it == g->buffers_gl.end() ? nullptr : &it->second;
}

// everything a draw needs, sent where it changed; false when the draw can't be made
bool Prepare(bool draw) {
    if (g->failed) return false;
    Program* p = draw ? Current() : nullptr;
    if (draw && (!p || !p->linked)) return false;
    // the textures this draw samples, for the barriers
    struct Bound {
        int binding;
        Storage* st;
        uint32_t handle;
    };
    Bound bound[DK_NUM_TEXTURE_BINDINGS];
    int nbound = 0;
    for (int attempt = 0; draw && attempt < 2; attempt++) {
        // (made again when the sampler descriptors filled up and started over in the middle)
        const uint32_t generation = g->sampler_generation;
        nbound = 0;
        for (auto& [binding, target] : p->meta.samplers) {
            if (binding < 0 || binding >= int(kUnits) || nbound >= DK_NUM_TEXTURE_BINDINGS) continue;
            const Context::Unit& u = g->units[binding];
            GLuint name = target == GL_TEXTURE_CUBE_MAP ? u.cube : target == GL_TEXTURE_3D ? u.tex3d : u.tex2d;
            auto it = g->textures.find(name);
            if (it == g->textures.end() || !it->second.st || it->second.st->type != (target == GL_TEXTURE_CUBE_MAP ? DkImageType_Cubemap
                                                                                         : target == GL_TEXTURE_3D       ? DkImageType_3D
                                                                                                                         : DkImageType_2D)) {
                Storage* n = g->null_texture.get();
                if (target != GL_TEXTURE_2D || !n) continue;
                bound[nbound++] = {binding, n, dkMakeTextureHandle(ImageDesc(n, 0, 1), SamplerDesc(SamplerParams{}, 1))};
                continue;
            }
            Texture& t = it->second;
            Storage* s = t.st.get();
            const SamplerParams* sp = &t.p;
            if (u.sampler) {
                auto si = g->samplers.find(u.sampler);
                if (si != g->samplers.end()) sp = &si->second;
            }
            uint32_t base = uint32_t(std::max(0, t.base_level));
            uint32_t top = std::min<uint32_t>(uint32_t(std::max(t.max_level, 0)), s->levels - 1);
            uint32_t count = top >= base ? top - base + 1 : 1;
            uint32_t img = ImageDesc(s, base, count);
            uint32_t smp = SamplerDesc(*sp, count);
            bound[nbound++] = {binding, s, dkMakeTextureHandle(img, smp)};
        }
        if (generation == g->sampler_generation) break;
    }
    // barriers: copies and blits before, rendering into what is sampled
    {
        DkBarrier mode = DkBarrier_None;
        uint32_t inv = 0;
        if (g->pending_transfer) {
            mode = DkBarrier_Full;
            inv |= DkInvalidateFlags_Image;
        } else {
            for (int i = 0; i < nbound; i++)
                if (bound[i].st && bound[i].st->render_epoch == g->epoch && g->pending_render) {
                    mode = DkBarrier_Fragments;
                    inv |= DkInvalidateFlags_Image;
                }
        }
        if (g->new_descs) inv |= DkInvalidateFlags_Descriptors;
        if (g->new_code) inv |= DkInvalidateFlags_Shader;
        if (mode != DkBarrier_None || inv) Barrier(mode, inv);
    }
    DkCmdBuf c = Cmd();
    if (g->dirty & Context::kDirtyDescSets) {
        dkCmdBufBindImageDescriptorSet(c, g->descs.Gpu(), kImageDescs);
        dkCmdBufBindSamplerDescriptorSet(c, g->descs.Gpu() + kImageDescs * sizeof(DkImageDescriptor), kSamplerDescs);
        g->dirty &= ~Context::kDirtyDescSets;
    }
    BindTargets();
    if (g->dirty & Context::kDirtyViewport) {
        DkViewport v{float(g->vp[0]), float(g->vp[1]), float(std::max(g->vp[2], 1)), float(std::max(g->vp[3], 1)), 0.0f, 1.0f};
        dkCmdBufSetViewports(c, 0, &v, 1);
        g->dirty &= ~Context::kDirtyViewport;
    }
    if (g->dirty & Context::kDirtyScissor) {
        DkScissor s{0, 0, 0xFFFF, 0xFFFF};
        if (g->scissor_test) {
            int x0 = std::max(g->sc[0], 0), y0 = std::max(g->sc[1], 0);
            int x1 = std::max(g->sc[0] + g->sc[2], x0), y1 = std::max(g->sc[1] + g->sc[3], y0);
            s = {uint32_t(x0), uint32_t(y0), uint32_t(x1 - x0), uint32_t(y1 - y0)};
        }
        dkCmdBufSetScissors(c, 0, &s, 1);
        g->dirty &= ~Context::kDirtyScissor;
    }
    if (!draw) return true;

    if (g->dirty & Context::kDirtyShaders) {
        const DkShader* sh[2] = {&p->shaders[0], &p->shaders[1]};
        dkCmdBufBindShaders(c, DkStageFlag_GraphicsMask, sh, 2);
        g->dirty &= ~Context::kDirtyShaders;
        g->dirty |= Context::kDirtyUbo | Context::kDirtyTextures;
    }
    if (g->dirty & Context::kDirtyRaster) {
        DkRasterizerState r;
        dkRasterizerStateDefaults(&r);
        r.rasterizerEnable = !g->discard;
        r.depthClampEnable = g->depth_clamp;
        DkPolygonMode pm = g->poly == GL_LINE ? DkPolygonMode_Line : g->poly == GL_POINT ? DkPolygonMode_Point : DkPolygonMode_Fill;
        r.polygonModeFront = pm;
        r.polygonModeBack = pm;
        r.cullMode = !g->cull ? DkFace_None : g->cull_face == GL_FRONT ? DkFace_Front : g->cull_face == GL_FRONT_AND_BACK ? DkFace_FrontAndBack : DkFace_Back;
        r.frontFace = g->front_face == GL_CW ? DkFrontFace_CW : DkFrontFace_CCW;
        r.provokingVertex = DkProvokingVertex_Last;
        r.depthBiasEnableMask = g->poffset_fill ? DkPolygonFlag_Fill : 0;
        dkCmdBufBindRasterizerState(c, &r);
        g->dirty &= ~Context::kDirtyRaster;
    }
    if (g->dirty & Context::kDirtyColor) {
        DkColorState cs;
        dkColorStateDefaults(&cs);
        cs.blendEnableMask = g->blend ? 1 : 0;
        dkCmdBufBindColorState(c, &cs);
        DkColorWriteState cw;
        dkColorWriteStateDefaults(&cw);
        uint32_t m = (g->cmask[0] ? DkColorMask_R : 0) | (g->cmask[1] ? DkColorMask_G : 0) | (g->cmask[2] ? DkColorMask_B : 0) |
                     (g->cmask[3] ? DkColorMask_A : 0);
        dkColorWriteStateSetMask(&cw, 0, m);
        dkCmdBufBindColorWriteState(c, &cw);
        g->dirty &= ~Context::kDirtyColor;
    }
    if (g->dirty & Context::kDirtyBlend) {
        DkBlendState b;
        dkBlendStateDefaults(&b);
        dkBlendStateSetOps(&b, BlendOp(g->beq_rgb), BlendOp(g->beq_a));
        dkBlendStateSetFactors(&b, BlendFactor(g->bsrc_rgb), BlendFactor(g->bdst_rgb), BlendFactor(g->bsrc_a), BlendFactor(g->bdst_a));
        dkCmdBufBindBlendStates(c, 0, &b, 1);
        g->dirty &= ~Context::kDirtyBlend;
    }
    if (g->dirty & Context::kDirtyBlendConst) {
        dkCmdBufSetBlendConst(c, g->bcolor[0], g->bcolor[1], g->bcolor[2], g->bcolor[3]);
        g->dirty &= ~Context::kDirtyBlendConst;
    }
    if (g->dirty & Context::kDirtyDepth) {
        DkDepthStencilState d;
        dkDepthStencilStateDefaults(&d);
        // GL: no depth writes without the depth test
        d.depthTestEnable = g->depth_test;
        d.depthWriteEnable = g->depth_test && g->dmask;
        d.depthCompareOp = Compare(g->dfunc);
        d.stencilTestEnable = g->stencil_test;
        d.stencilFrontFailOp = d.stencilBackFailOp = StencilOp(g->sfail);
        d.stencilFrontDepthFailOp = d.stencilBackDepthFailOp = StencilOp(g->szfail);
        d.stencilFrontPassOp = d.stencilBackPassOp = StencilOp(g->spass);
        d.stencilFrontCompareOp = d.stencilBackCompareOp = Compare(g->sfunc);
        dkCmdBufBindDepthStencilState(c, &d);
        g->dirty &= ~Context::kDirtyDepth;
    }
    if (g->dirty & Context::kDirtyStencilRef) {
        dkCmdBufSetStencil(c, DkFace_FrontAndBack, uint8_t(g->swmask), uint8_t(g->sref), uint8_t(g->sfmask));
        g->dirty &= ~Context::kDirtyStencilRef;
    }
    if (g->dirty & Context::kDirtyDepthBias) {
        dkCmdBufSetDepthBias(c, g->punits, 0.0f, g->pfactor);
        g->dirty &= ~Context::kDirtyDepthBias;
    }
    if (g->dirty & Context::kDirtyPointSize) {
        dkCmdBufSetPointSize(c, g->point_size);
        dkCmdBufSetLineWidth(c, g->line_width);
        g->dirty &= ~Context::kDirtyPointSize;
    }
    if (g->dirty & Context::kDirtyVertex) {
        VertexArray& va = Vao();
        DkVtxAttribState attribs[kAttribs];
        DkVtxBufferState bufs[kAttribs];
        DkBufExtents ext[kAttribs];
        std::memset(attribs, 0, sizeof attribs);
        uint32_t nbufs = 0;
        // a buffer slot for each binding the enabled attributes use, and one for every constant attribute
        for (uint32_t i = 0; i < kAttribs; i++) {
            bufs[i] = {0, 0};
            ext[i] = {0, 0};
        }
        uint32_t used_bindings = 0;
        for (uint32_t i = 0; i < kAttribs; i++) {
            const VertexArray::Attrib& a = va.a[i];
            DkVtxAttribState& s = attribs[i];
            if (a.on) {
                uint32_t bi = std::min<uint32_t>(a.binding, kAttribs - 1);
                const VertexArray::Binding& b = va.b[bi];
                Buffer* buf = BufferObj(b.buf);
                if (buf && buf->mem && AttribFormat(a, s)) {
                    s.bufferId = bi;
                    s.isFixed = 0;
                    s.offset = a.rel;
                    if (!(used_bindings >> bi & 1)) {
                        used_bindings |= 1u << bi;
                        uint32_t off = uint32_t(std::min<GLintptr>(b.off, buf->size));
                        ext[bi] = {buf->mem.Gpu() + off, buf->size - off};
                        bufs[bi] = {uint32_t(b.stride), 0};
                        buf->used = g->serial;
                    }
                    nbufs = std::max(nbufs, bi + 1);
                    continue;
                }
            }
            // not an array: GL's current value, (0, 0, 0, 1) unless glVertexAttrib4f said otherwise
            s.isFixed = 1;
            s.size = DkVtxAttribSize_1x32;
            s.type = DkVtxAttribType_Float;
            const float* v = g->attrib_value[i];
            if (v[0] != 0.0f || v[1] != 0.0f || v[2] != 0.0f || v[3] != 1.0f) {
                // a 16 byte buffer read with stride 0 in a slot no binding uses
                for (uint32_t slot = kAttribs; slot-- > 0;) {
                    if (used_bindings >> slot & 1) continue;
                    Alloc tmp = g->staging.Get(16, 16);
                    if (!tmp) break;
                    std::memcpy(tmp.Cpu(), v, 16);
                    Defer([tmp] { g->staging.Put(tmp); });
                    used_bindings |= 1u << slot;
                    ext[slot] = {tmp.Gpu(), 16};
                    bufs[slot] = {0, 0};
                    s.isFixed = 0;
                    s.bufferId = slot;
                    s.offset = 0;
                    s.size = DkVtxAttribSize_4x32;
                    nbufs = std::max(nbufs, slot + 1);
                    break;
                }
            }
        }
        dkCmdBufBindVtxAttribState(c, attribs, kAttribs);
        dkCmdBufBindVtxBufferState(c, bufs, std::max<uint32_t>(nbufs, 1));
        dkCmdBufBindVtxBuffers(c, 0, ext, std::max<uint32_t>(nbufs, 1));
        g->dirty &= ~Context::kDirtyVertex;
    }
    if (g->dirty & Context::kDirtyUbo) {
        for (uint32_t b = 0; b < kUboBindings; b++) {
            if (!(p->meta.ubos >> b & 1)) continue;
            DkGpuAddr addr = 0;
            uint32_t size = 0;
            if (int(b) == dkglsl::kLooseBinding && p->loose) {
                addr = p->loose.Gpu();
                size = AlignUp(p->meta.loose_size, 16);
            } else if (Buffer* buf = BufferObj(g->ubo[b].buf); buf && buf->mem) {
                uint32_t off = uint32_t(std::min<GLintptr>(g->ubo[b].off, buf->size));
                addr = buf->mem.Gpu() + off;
                size = uint32_t(std::min<GLsizeiptr>(g->ubo[b].size ? g->ubo[b].size : buf->size - off, buf->size - off));
                size = std::min<uint32_t>(AlignUp(size, 16), DK_UNIFORM_BUF_MAX_SIZE);
                buf->used = g->serial;
            }
            if (!addr) continue;
            dkCmdBufBindUniformBuffer(c, DkStage_Vertex, b, addr, size);
            dkCmdBufBindUniformBuffer(c, DkStage_Fragment, b, addr, size);
        }
        g->dirty &= ~Context::kDirtyUbo;
    }
    if (p->loose && p->loose_dirty) {
        dkCmdBufPushConstants(c, p->loose.Gpu(), AlignUp(p->meta.loose_size, 16), 0, uint32_t(p->loose_data.size()), p->loose_data.data());
        p->loose_dirty = false;
    }
    if (g->dirty & Context::kDirtyTextures) {
        for (int i = 0; i < nbound; i++) {
            if (!bound[i].st) continue;
            dkCmdBufBindTexture(c, DkStage_Fragment, uint32_t(bound[i].binding), bound[i].handle);
            if (p->meta.vs_samplers) dkCmdBufBindTexture(c, DkStage_Vertex, uint32_t(bound[i].binding), bound[i].handle);
        }
        g->dirty &= ~Context::kDirtyTextures;
    }
    for (int i = 0; i < nbound; i++)
        if (bound[i].st) bound[i].st->use_epoch = g->epoch;
    return true;
}

DkPrimitive Primitive(GLenum mode) {
    if (mode <= GL_TRIANGLE_FAN) return DkPrimitive(mode);
    return DkPrimitive_Triangles;
}

// ------------------------------------------------------------------------------------------------ framebuffers

Storage* ReadSource(bool depth) {
    if (!g->fb_read) return depth ? nullptr : WindowImage();
    auto it = g->framebuffers.find(g->fb_read);
    if (it == g->framebuffers.end()) return nullptr;
    if (depth) return AttachmentStorage(it->second.depth);
    if (it->second.read == GL_NONE) return nullptr;
    return AttachmentStorage(it->second.color);
}

Storage* DrawDest(bool depth) {
    if (!g->fb_draw) return depth ? nullptr : WindowImage();
    auto it = g->framebuffers.find(g->fb_draw);
    if (it == g->framebuffers.end()) return nullptr;
    if (depth) return AttachmentStorage(it->second.depth);
    if (it->second.draw == GL_NONE) return nullptr;
    return AttachmentStorage(it->second.color);
}

void Blit(Storage* src, Storage* dst, GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, bool linear) {
    if (!src || !dst) return;
    uint32_t flags = linear ? DkBlitFlag_FilterLinear : DkBlitFlag_FilterNearest;
    if ((sx1 < sx0) != (dx1 < dx0)) flags |= DkBlitFlag_FlipX;
    if ((sy1 < sy0) != (dy1 < dy0)) flags |= DkBlitFlag_FlipY;
    auto norm = [](GLint& a, GLint& b) {
        if (b < a) std::swap(a, b);
    };
    norm(sx0, sx1);
    norm(sy0, sy1);
    norm(dx0, dx1);
    norm(dy0, dy1);
    // clipped to both images (GL leaves pixels outside alone)
    auto clip = [](GLint& a, GLint& b, uint32_t size) {
        a = std::clamp<GLint>(a, 0, GLint(size));
        b = std::clamp<GLint>(b, 0, GLint(size));
    };
    clip(sx0, sx1, src->w);
    clip(sy0, sy1, src->h);
    clip(dx0, dx1, dst->w);
    clip(dy0, dy1, dst->h);
    if (sx1 <= sx0 || sy1 <= sy0 || dx1 <= dx0 || dy1 <= dy0) return;
    BeforeTransfer();
    DkImageView a = View(src), b = View(dst);
    DkImageRect sr{uint32_t(sx0), uint32_t(sy0), 0, uint32_t(sx1 - sx0), uint32_t(sy1 - sy0), 1};
    DkImageRect dr{uint32_t(dx0), uint32_t(dy0), 0, uint32_t(dx1 - dx0), uint32_t(dy1 - dy0), 1};
    if (sr.width == dr.width && sr.height == dr.height && !(flags & (DkBlitFlag_FlipX | DkBlitFlag_FlipY)) && src->fmt.dk == dst->fmt.dk)
        dkCmdBufCopyImage(Cmd(), &a, &sr, &b, &dr, 0);
    else
        dkCmdBufBlitImage(Cmd(), &a, &sr, &b, &dr, flags, 0);
    AfterTransfer(src, dst);
}

// ------------------------------------------------------------------------------------------------ GL entry points

void APIENTRY d_glActiveTexture(GLenum t) {
    g->active = std::min<GLuint>(t - GL_TEXTURE0, kUnits - 1);
}

void APIENTRY d_glAttachShader(GLuint prog, GLuint sh) {
    auto it = g->programs.find(prog);
    auto s = g->shaders.find(sh);
    if (it == g->programs.end() || s == g->shaders.end()) return;
    if (s->second.type == GL_VERTEX_SHADER) it->second->vs = sh;
    else it->second->fs = sh;
}

void APIENTRY d_glBindBuffer(GLenum target, GLuint b) {
    if (b && !g->buffers_gl.count(b)) g->buffers_gl.emplace(b, Buffer{});
    switch (target) {
        case GL_ARRAY_BUFFER: g->array_buffer = b; break;
        case GL_ELEMENT_ARRAY_BUFFER: Vao().element = b; break;
        case GL_UNIFORM_BUFFER: g->uniform_buffer = b; break;
        case GL_PIXEL_PACK_BUFFER: g->pixel_pack = b; break;
        default: break;
    }
}

GLuint BufferFor(GLenum target) {
    switch (target) {
        case GL_ARRAY_BUFFER: return g->array_buffer;
        case GL_ELEMENT_ARRAY_BUFFER: return Vao().element;
        case GL_UNIFORM_BUFFER: return g->uniform_buffer;
        case GL_PIXEL_PACK_BUFFER: return g->pixel_pack;
        default: return 0;
    }
}

void APIENTRY d_glBindBufferRange(GLenum target, GLuint index, GLuint b, GLintptr off, GLsizeiptr size) {
    if (target != GL_UNIFORM_BUFFER || index >= kUboBindings) return;
    if (b && !g->buffers_gl.count(b)) g->buffers_gl.emplace(b, Buffer{});
    g->ubo[index] = {b, off, size};
    g->uniform_buffer = b;
    g->dirty |= Context::kDirtyUbo;
}

void APIENTRY d_glBindBufferBase(GLenum target, GLuint index, GLuint b) { d_glBindBufferRange(target, index, b, 0, 0); }

void APIENTRY d_glBindFramebuffer(GLenum target, GLuint fb) {
    if (fb && !g->framebuffers.count(fb)) g->framebuffers.emplace(fb, Framebuffer{});
    if (target == GL_FRAMEBUFFER || target == GL_DRAW_FRAMEBUFFER) {
        if (g->fb_draw != fb) g->dirty |= Context::kDirtyTargets;
        g->fb_draw = fb;
    }
    if (target == GL_FRAMEBUFFER || target == GL_READ_FRAMEBUFFER) g->fb_read = fb;
}

void APIENTRY d_glBindSampler(GLuint unit, GLuint s) {
    if (unit >= kUnits) return;
    if (s && !g->samplers.count(s)) g->samplers.emplace(s, SamplerParams{});
    g->units[unit].sampler = s;
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glBindTexture(GLenum target, GLuint t) {
    if (t) {
        auto it = g->textures.find(t);
        if (it == g->textures.end()) it = g->textures.emplace(t, Texture{}).first;
        if (!it->second.target) it->second.target = target;
    }
    Context::Unit& u = g->units[g->active];
    switch (target) {
        case GL_TEXTURE_2D: u.tex2d = t; break;
        case GL_TEXTURE_CUBE_MAP: u.cube = t; break;
        case GL_TEXTURE_3D: u.tex3d = t; break;
        default: break;
    }
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glBindVertexArray(GLuint v) {
    if (v && !g->vaos.count(v)) g->vaos.emplace(v, VertexArray{});
    g->vao = v;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glBindVertexBuffer(GLuint binding, GLuint b, GLintptr off, GLsizei stride) {
    if (binding >= kAttribs) return;
    if (b && !g->buffers_gl.count(b)) g->buffers_gl.emplace(b, Buffer{});
    Vao().b[binding] = {b, off, stride};
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glBlendColor(GLfloat r, GLfloat gg, GLfloat b, GLfloat a) {
    g->bcolor[0] = r, g->bcolor[1] = gg, g->bcolor[2] = b, g->bcolor[3] = a;
    g->dirty |= Context::kDirtyBlendConst;
}

void APIENTRY d_glBlendEquation(GLenum e) {
    g->beq_rgb = g->beq_a = e;
    g->dirty |= Context::kDirtyBlend;
}

void APIENTRY d_glBlendFunc(GLenum s, GLenum d) {
    g->bsrc_rgb = g->bsrc_a = s;
    g->bdst_rgb = g->bdst_a = d;
    g->dirty |= Context::kDirtyBlend;
}

void APIENTRY d_glBlendFuncSeparate(GLenum sr, GLenum dr, GLenum sa, GLenum da) {
    g->bsrc_rgb = sr, g->bdst_rgb = dr, g->bsrc_a = sa, g->bdst_a = da;
    g->dirty |= Context::kDirtyBlend;
}

void APIENTRY d_glBlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1,
                                  GLbitfield mask, GLenum filter) {
    if (mask & GL_COLOR_BUFFER_BIT) Blit(ReadSource(false), DrawDest(false), sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, filter == GL_LINEAR);
    if (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT))
        Blit(ReadSource(true), DrawDest(true), sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, false);
}

// a buffer's storage made again: the old one lives until the GPU is past what used it
void Respecify(Buffer& b, GLsizeiptr size, const void* data) {
    if (b.mem) {
        Alloc old = b.mem;
        Defer([old] { g->buffers.Put(old); });
    }
    b.size = uint32_t(std::max<GLsizeiptr>(size, 1));
    b.mem = g->buffers.Get(AlignUp(b.size, 256), 256);
    b.used = 0;
    if (b.mem && data) std::memcpy(b.mem.Cpu(), data, size_t(size));
    g->dirty |= Context::kDirtyVertex | Context::kDirtyUbo;
}

void APIENTRY d_glBufferData(GLenum target, GLsizeiptr size, const void* data, GLenum) {
    if (Buffer* b = BufferObj(BufferFor(target))) Respecify(*b, size, data);
}

void APIENTRY d_glBufferStorage(GLenum target, GLsizeiptr size, const void* data, GLbitfield) {
    if (Buffer* b = BufferObj(BufferFor(target))) Respecify(*b, size, data);
}

void APIENTRY d_glBufferSubData(GLenum target, GLintptr off, GLsizeiptr size, const void* data) {
    Buffer* b = BufferObj(BufferFor(target));
    if (!b || !b->mem || off < 0 || off + size > GLsizeiptr(b->size)) return;
    if (b->used > g->done) {
        // the GPU may still read the old bytes: a new storage with them, then the change
        std::vector<uint8_t> keep(b->mem.Cpu(), b->mem.Cpu() + b->size);
        Respecify(*b, b->size, keep.data());
    }
    std::memcpy(b->mem.Cpu() + off, data, size_t(size));
}

void APIENTRY d_glGetBufferSubData(GLenum target, GLintptr off, GLsizeiptr size, void* data) {
    Buffer* b = BufferObj(BufferFor(target));
    if (!b || !b->mem) return;
    WaitFor(b->used);
    std::memcpy(data, b->mem.Cpu() + off, size_t(size));
}

GLenum APIENTRY d_glCheckFramebufferStatus(GLenum) { return GL_FRAMEBUFFER_COMPLETE; }

void APIENTRY d_glClear(GLbitfield mask) {
    if (g->failed) return;
    if (g->pending_transfer) Barrier(DkBarrier_Full, DkInvalidateFlags_Image);
    Prepare(false);
    DkCmdBuf c = Cmd();
    if ((mask & GL_COLOR_BUFFER_BIT) && g->targets_have_color) {
        uint32_t m = (g->cmask[0] ? 1 : 0) | (g->cmask[1] ? 2 : 0) | (g->cmask[2] ? 4 : 0) | (g->cmask[3] ? 8 : 0);
        if (m) dkCmdBufClearColorFloat(c, 0, m, g->clear_color[0], g->clear_color[1], g->clear_color[2], g->clear_color[3]);
    }
    bool depth = (mask & GL_DEPTH_BUFFER_BIT) && g->dmask && g->targets_have_depth;
    uint8_t smask = (mask & GL_STENCIL_BUFFER_BIT) && g->targets_have_depth ? uint8_t(g->swmask) : 0;
    if (depth || smask) dkCmdBufClearDepthStencil(c, depth, std::clamp(g->clear_depth, 0.0f, 1.0f), smask, uint8_t(g->clear_stencil));
    MarkRendered();
}

void APIENTRY d_glClearColor(GLfloat r, GLfloat gg, GLfloat b, GLfloat a) {
    g->clear_color[0] = r, g->clear_color[1] = gg, g->clear_color[2] = b, g->clear_color[3] = a;
}
void APIENTRY d_glClearDepth(GLdouble d) { g->clear_depth = float(d); }
void APIENTRY d_glClearStencil(GLint s) { g->clear_stencil = s; }

GLenum APIENTRY d_glClientWaitSync(GLsync s, GLbitfield, GLuint64 timeout) {
    Sync* sy = reinterpret_cast<Sync*>(s);
    if (!sy) return GL_WAIT_FAILED;
    Poll();
    if (g->done >= sy->serial) return GL_ALREADY_SIGNALED;
    if (sy->serial >= g->serial) Submit();
    while (g->done < sy->serial && !g->inflight.empty()) {
        int64_t wait = timeout > 4'000'000'000ull ? 4'000'000'000ll : int64_t(timeout);
        if (dkFenceWait(&g->inflight.front().fence, wait) != DkResult_Success) {
            Poll();
            return g->done >= sy->serial ? GL_CONDITION_SATISFIED : GL_TIMEOUT_EXPIRED;
        }
        Poll();
    }
    return GL_CONDITION_SATISFIED;
}

void APIENTRY d_glColorMask(GLboolean r, GLboolean gg, GLboolean b, GLboolean a) {
    g->cmask[0] = r, g->cmask[1] = gg, g->cmask[2] = b, g->cmask[3] = a;
    g->dirty |= Context::kDirtyColor;
}

void APIENTRY d_glCompileShader(GLuint) {}

void APIENTRY d_glCompressedTexImage2D(GLenum target, GLint level, GLenum internal, GLsizei w, GLsizei h, GLint, GLsizei size, const void* data) {
    TexImage(target, level, internal, w, h, 1, 0, data, size_t(size));
}

void APIENTRY d_glCompressedTexImage3D(GLenum target, GLint level, GLenum internal, GLsizei w, GLsizei h, GLsizei d, GLint, GLsizei size,
                                       const void* data) {
    TexImage(target, level, internal, w, h, d, 0, data, size_t(size));
}

void APIENTRY d_glCopyImageSubData(GLuint src, GLenum, GLint slevel, GLint sx, GLint sy, GLint sz, GLuint dst, GLenum, GLint dlevel, GLint dx,
                                   GLint dy, GLint dz, GLsizei w, GLsizei h, GLsizei d) {
    Storage *a = AttachmentStorage(src), *b = AttachmentStorage(dst);
    if (!a || !b || w <= 0 || h <= 0 || d <= 0) return;
    BeforeTransfer();
    DkImageView va = View(a, uint32_t(slevel)), vb = View(b, uint32_t(dlevel));
    DkImageRect sr{uint32_t(sx), uint32_t(sy), uint32_t(sz), uint32_t(w), uint32_t(h), uint32_t(d)};
    DkImageRect dr{uint32_t(dx), uint32_t(dy), uint32_t(dz), uint32_t(w), uint32_t(h), uint32_t(d)};
    dkCmdBufCopyImage(Cmd(), &va, &sr, &vb, &dr, 0);
    AfterTransfer(a, b);
}

GLuint APIENTRY d_glCreateProgram() {
    GLuint n = g->next_name++;
    g->programs[n] = std::make_unique<Program>();
    return n;
}

GLuint APIENTRY d_glCreateShader(GLenum type) {
    GLuint n = g->next_name++;
    g->shaders[n] = Shader{type, {}};
    return n;
}

void APIENTRY d_glCullFace(GLenum f) {
    g->cull_face = f;
    g->dirty |= Context::kDirtyRaster;
}

void APIENTRY d_glDeleteBuffers(GLsizei n, const GLuint* b) {
    for (GLsizei i = 0; i < n; i++) {
        auto it = g->buffers_gl.find(b[i]);
        if (it == g->buffers_gl.end()) continue;
        Alloc m = it->second.mem;
        if (m) Defer([m] { g->buffers.Put(m); });
        g->buffers_gl.erase(it);
        if (g->array_buffer == b[i]) g->array_buffer = 0;
    }
    g->dirty |= Context::kDirtyVertex | Context::kDirtyUbo;
}

void APIENTRY d_glDeleteFramebuffers(GLsizei n, const GLuint* f) {
    for (GLsizei i = 0; i < n; i++) {
        g->framebuffers.erase(f[i]);
        if (g->fb_draw == f[i]) g->fb_draw = 0, g->dirty |= Context::kDirtyTargets;
        if (g->fb_read == f[i]) g->fb_read = 0;
    }
}

void APIENTRY d_glDeleteProgram(GLuint p) {
    if (g->program == p) g->program = 0;
    g->programs.erase(p);
}

void APIENTRY d_glDeleteQueries(GLsizei n, const GLuint* q) {
    for (GLsizei i = 0; i < n; i++) {
        auto it = g->queries.find(q[i]);
        if (it == g->queries.end()) continue;
        Alloc m = it->second.mem;
        if (m) Defer([m] { g->readback.Put(m); });
        g->queries.erase(it);
    }
}

void APIENTRY d_glDeleteSamplers(GLsizei n, const GLuint* s) {
    for (GLsizei i = 0; i < n; i++) g->samplers.erase(s[i]);
}

void APIENTRY d_glDeleteShader(GLuint s) { g->shaders.erase(s); }

void APIENTRY d_glDeleteSync(GLsync s) { delete reinterpret_cast<Sync*>(s); }

void APIENTRY d_glDeleteTextures(GLsizei n, const GLuint* t) {
    for (GLsizei i = 0; i < n; i++) {
        g->textures.erase(t[i]);
        for (Context::Unit& u : g->units) {
            if (u.tex2d == t[i]) u.tex2d = 0;
            if (u.cube == t[i]) u.cube = 0;
            if (u.tex3d == t[i]) u.tex3d = 0;
        }
    }
    g->dirty |= Context::kDirtyTextures | Context::kDirtyTargets;
}

void APIENTRY d_glDepthFunc(GLenum f) {
    g->dfunc = f;
    g->dirty |= Context::kDirtyDepth;
}

void APIENTRY d_glDepthMask(GLboolean m) {
    g->dmask = m;
    g->dirty |= Context::kDirtyDepth;
}

void SetCap(GLenum cap, bool on) {
    switch (cap) {
        case GL_BLEND: g->blend = on, g->dirty |= Context::kDirtyColor; break;
        case GL_DEPTH_TEST: g->depth_test = on, g->dirty |= Context::kDirtyDepth; break;
        case GL_STENCIL_TEST: g->stencil_test = on, g->dirty |= Context::kDirtyDepth; break;
        case GL_CULL_FACE: g->cull = on, g->dirty |= Context::kDirtyRaster; break;
        case GL_SCISSOR_TEST: g->scissor_test = on, g->dirty |= Context::kDirtyScissor; break;
        case GL_POLYGON_OFFSET_FILL: g->poffset_fill = on, g->dirty |= Context::kDirtyRaster; break;
        case GL_DEPTH_CLAMP: g->depth_clamp = on, g->dirty |= Context::kDirtyRaster; break;
        case GL_RASTERIZER_DISCARD: g->discard = on, g->dirty |= Context::kDirtyRaster; break;
        default: break;
    }
}

void APIENTRY d_glDisable(GLenum cap) { SetCap(cap, false); }
void APIENTRY d_glEnable(GLenum cap) { SetCap(cap, true); }

void APIENTRY d_glDisableVertexAttribArray(GLuint i) {
    if (i < kAttribs) Vao().a[i].on = false;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glEnableVertexAttribArray(GLuint i) {
    if (i < kAttribs) Vao().a[i].on = true;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    if (count <= 0 || !Prepare(true)) return;
    dkCmdBufDraw(Cmd(), Primitive(mode), uint32_t(count), 1, uint32_t(first), 0);
    MarkRendered();
}

void DrawIndexed(GLenum mode, GLsizei count, GLenum type, const void* offset, GLint base) {
    if (count <= 0) return;
    Buffer* ib = BufferObj(Vao().element);
    if (!ib || !ib->mem || !Prepare(true)) return;
    uint32_t size = type == GL_UNSIGNED_INT ? 4 : type == GL_UNSIGNED_SHORT ? 2 : 1;
    DkIdxFormat f = size == 4 ? DkIdxFormat_Uint32 : size == 2 ? DkIdxFormat_Uint16 : DkIdxFormat_Uint8;
    uintptr_t off = reinterpret_cast<uintptr_t>(offset);
    DkCmdBuf c = Cmd();
    // the index buffer's address with the offset in it, so firstIndex stays 0 (the offset need not be a whole index)
    dkCmdBufBindIdxBuffer(c, f, ib->mem.Gpu() + off);
    ib->used = g->serial;
    dkCmdBufDrawIndexed(c, Primitive(mode), uint32_t(count), 1, 0, base, 0);
    MarkRendered();
}

void APIENTRY d_glDrawElements(GLenum mode, GLsizei count, GLenum type, const void* off) { DrawIndexed(mode, count, type, off, 0); }
void APIENTRY d_glDrawElementsBaseVertex(GLenum mode, GLsizei count, GLenum type, const void* off, GLint base) {
    DrawIndexed(mode, count, type, off, base);
}

void APIENTRY d_glDrawBuffer(GLenum b) {
    if (!g->fb_draw) return;
    auto it = g->framebuffers.find(g->fb_draw);
    if (it != g->framebuffers.end()) it->second.draw = b;
    g->dirty |= Context::kDirtyTargets;
}

void APIENTRY d_glReadBuffer(GLenum b) {
    if (!g->fb_read) return;
    auto it = g->framebuffers.find(g->fb_read);
    if (it != g->framebuffers.end()) it->second.read = b;
}

GLsync APIENTRY d_glFenceSync(GLenum, GLbitfield) {
    Sync* s = new Sync;
    s->serial = g->serial;
    // an empty batch has nothing to wait for
    if (!g->recorded) s->serial = g->serial - 1;
    return reinterpret_cast<GLsync>(s);
}

void APIENTRY d_glFinish() {
    Idle();
    FlushCache(false);
}

void APIENTRY d_glFlush() { Submit(); }

void APIENTRY d_glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum, GLuint tex, GLint level) {
    GLuint fb = target == GL_READ_FRAMEBUFFER ? g->fb_read : g->fb_draw;
    auto it = g->framebuffers.find(fb);
    if (it == g->framebuffers.end()) return;
    if (attachment == GL_COLOR_ATTACHMENT0) it->second.color = tex, it->second.color_level = level;
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT || attachment == GL_DEPTH_ATTACHMENT)
        it->second.depth = tex, it->second.depth_level = level;
    g->dirty |= Context::kDirtyTargets;
}

void APIENTRY d_glFrontFace(GLenum f) {
    g->front_face = f;
    g->dirty |= Context::kDirtyRaster;
}

GLuint NewName() { return g->next_name++; }

void APIENTRY d_glGenBuffers(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->buffers_gl.emplace(o[i] = NewName(), Buffer{});
}
void APIENTRY d_glGenFramebuffers(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->framebuffers.emplace(o[i] = NewName(), Framebuffer{});
}
void APIENTRY d_glGenQueries(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->queries.emplace(o[i] = NewName(), Query{});
}
void APIENTRY d_glGenSamplers(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->samplers.emplace(o[i] = NewName(), SamplerParams{});
}
void APIENTRY d_glGenTextures(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->textures.emplace(o[i] = NewName(), Texture{});
}
void APIENTRY d_glGenVertexArrays(GLsizei n, GLuint* o) {
    for (GLsizei i = 0; i < n; i++) g->vaos.emplace(o[i] = NewName(), VertexArray{});
}

void APIENTRY d_glGenerateMipmap(GLenum target) {
    Texture* t = Bound(target);
    if (!t || !t->st || t->st->type != DkImageType_2D) return;
    Storage* s = t->st.get();
    for (uint32_t l = 1; l < s->levels; l++) {
        BeforeTransfer();
        DkImageView a = View(s, l - 1), b = View(s, l);
        DkImageRect sr{0, 0, 0, LevelSize(s->w, l - 1), LevelSize(s->h, l - 1), 1};
        DkImageRect dr{0, 0, 0, LevelSize(s->w, l), LevelSize(s->h, l), 1};
        dkCmdBufBlitImage(Cmd(), &a, &sr, &b, &dr, DkBlitFlag_FilterLinear, 0);
        AfterTransfer(s);
    }
}

GLenum APIENTRY d_glGetError() { return GL_NO_ERROR; }

void APIENTRY d_glGetIntegerv(GLenum what, GLint* v) {
    switch (what) {
        case GL_MAJOR_VERSION: *v = 4; break;
        case GL_MINOR_VERSION: *v = 6; break;
        case GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT: *v = DK_UNIFORM_BUF_ALIGNMENT; break;
        case GL_MAX_TEXTURE_SIZE: *v = 16384; break;
        case GL_VERTEX_ARRAY_BINDING: *v = GLint(g->vao); break;
        case GL_NUM_EXTENSIONS: *v = 2; break;
        case GL_CURRENT_PROGRAM: *v = GLint(g->program); break;
        case GL_DRAW_FRAMEBUFFER_BINDING: *v = GLint(g->fb_draw); break;
        case GL_READ_FRAMEBUFFER_BINDING: *v = GLint(g->fb_read); break;
        case GL_MAX_UNIFORM_BLOCK_SIZE: *v = DK_UNIFORM_BUF_MAX_SIZE; break;
        default: *v = 0; break;
    }
}

void APIENTRY d_glGetFloatv(GLenum what, GLfloat* v) {
    if (what == 0x84FF) *v = 16.0f;  // GL_MAX_TEXTURE_MAX_ANISOTROPY
    else *v = 0.0f;
}

void APIENTRY d_glGetProgramInfoLog(GLuint p, GLsizei max, GLsizei* len, GLchar* out) {
    auto it = g->programs.find(p);
    std::string s = it == g->programs.end() ? "" : it->second->log;
    GLsizei n = std::min<GLsizei>(GLsizei(s.size()), max > 0 ? max - 1 : 0);
    if (out && max > 0) {
        std::memcpy(out, s.data(), size_t(n));
        out[n] = 0;
    }
    if (len) *len = n;
}

void APIENTRY d_glGetProgramiv(GLuint p, GLenum what, GLint* v) {
    auto it = g->programs.find(p);
    if (it == g->programs.end()) {
        *v = 0;
        return;
    }
    if (what == GL_LINK_STATUS) *v = it->second->linked ? GL_TRUE : GL_FALSE;
    else if (what == GL_INFO_LOG_LENGTH) *v = GLint(it->second->log.size() + 1);
    else *v = 0;
}

void APIENTRY d_glGetQueryObjectuiv(GLuint id, GLenum what, GLuint* v) {
    auto it = g->queries.find(id);
    if (it == g->queries.end() || !it->second.mem) {
        *v = what == GL_QUERY_RESULT_AVAILABLE ? GL_TRUE : 0;
        return;
    }
    Query& q = it->second;
    if (what == GL_QUERY_RESULT_AVAILABLE) {
        Poll();
        if (q.serial >= g->serial) Submit();
        *v = g->done >= q.serial ? GL_TRUE : GL_FALSE;
        return;
    }
    WaitFor(q.serial);
    dkMemBlockFlushCpuCache(q.mem.b->mb, q.mem.off, 32);
    uint64_t r[4];
    std::memcpy(r, q.mem.Cpu(), 32);
    if (q.target == GL_TIME_ELAPSED) *v = GLuint(std::min<uint64_t>(dkTimestampToNs(r[3] - r[1]), 0xFFFFFFFFu));
    else *v = GLuint(std::min<uint64_t>(r[2] - r[0], 0xFFFFFFFFu));
}

void APIENTRY d_glGetShaderInfoLog(GLuint, GLsizei max, GLsizei* len, GLchar* out) {
    if (out && max > 0) out[0] = 0;
    if (len) *len = 0;
}

void APIENTRY d_glGetShaderiv(GLuint, GLenum what, GLint* v) {
    // compiled when the program links, both stages together
    *v = what == GL_COMPILE_STATUS ? GL_TRUE : 0;
}

const GLubyte* APIENTRY d_glGetString(GLenum what) {
    switch (what) {
        case GL_VENDOR: return reinterpret_cast<const GLubyte*>("SantiBros");
        case GL_RENDERER: return reinterpret_cast<const GLubyte*>("deko3d (Tegra X1)");
        case GL_VERSION: return reinterpret_cast<const GLubyte*>("4.6 (GL on deko3d)");
        case GL_SHADING_LANGUAGE_VERSION: return reinterpret_cast<const GLubyte*>("4.50");
        default: return reinterpret_cast<const GLubyte*>("");
    }
}

const GLubyte* APIENTRY d_glGetStringi(GLenum what, GLuint i) {
    if (what == GL_EXTENSIONS && i < 2) return reinterpret_cast<const GLubyte*>(g->strings_ext[i].c_str());
    return nullptr;
}

GLuint APIENTRY d_glGetUniformBlockIndex(GLuint, const GLchar*) { return GL_INVALID_INDEX; }

GLint APIENTRY d_glGetUniformLocation(GLuint prog, const GLchar* name) {
    auto it = g->programs.find(prog);
    if (it == g->programs.end()) return -1;
    const auto& loose = it->second->meta.loose;
    for (size_t i = 0; i < loose.size(); i++)
        if (loose[i].name == name) return GLint(i);
    return -1;
}

void APIENTRY d_glLineWidth(GLfloat w) {
    g->line_width = w;
    g->dirty |= Context::kDirtyPointSize;
}

void APIENTRY d_glLinkProgram(GLuint prog) {
    auto it = g->programs.find(prog);
    if (it == g->programs.end()) return;
    Link(*it->second);
    if (!it->second->linked) LOG_FIRST(8, "deko3d: a program did not link: %s", it->second->log.c_str());
    if (g->program == prog) g->dirty |= Context::kDirtyShaders;
}

void* APIENTRY d_glMapBufferRange(GLenum target, GLintptr off, GLsizeiptr, GLbitfield access) {
    Buffer* b = BufferObj(BufferFor(target));
    if (!b || !b->mem) return nullptr;
    // without GL_MAP_UNSYNCHRONIZED_BIT (or a persistent mapping, which the renderer fences itself) GL waits for the GPU
    if (!(access & (GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_INVALIDATE_BUFFER_BIT | GL_MAP_INVALIDATE_RANGE_BIT)))
        WaitFor(b->used);
    return b->mem.Cpu() + off;
}

GLboolean APIENTRY d_glUnmapBuffer(GLenum) { return GL_TRUE; }

void APIENTRY d_glPixelStorei(GLenum what, GLint v) {
    switch (what) {
        case GL_UNPACK_ALIGNMENT: g->unpack_align = v; break;
        case GL_UNPACK_ROW_LENGTH: g->unpack_row = v; break;
        case GL_PACK_ALIGNMENT: g->pack_align = v; break;
        case GL_PACK_ROW_LENGTH: g->pack_row = v; break;
        default: break;
    }
}

void APIENTRY d_glPointSize(GLfloat s) {
    g->point_size = s;
    g->dirty |= Context::kDirtyPointSize;
}

void APIENTRY d_glPolygonMode(GLenum, GLenum mode) {
    g->poly = mode;
    g->dirty |= Context::kDirtyRaster;
}

void APIENTRY d_glPolygonOffset(GLfloat factor, GLfloat units) {
    g->pfactor = factor;
    g->punits = units;
    g->dirty |= Context::kDirtyDepthBias;
}

void APIENTRY d_glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void* out) {
    if (w <= 0 || h <= 0 || !out) return;
    bool depth = format == GL_DEPTH_STENCIL || format == GL_DEPTH_COMPONENT;
    Storage* s = ReadSource(depth);
    if (!s) return;
    x = std::clamp<GLint>(x, 0, GLint(s->w) - 1);
    y = std::clamp<GLint>(y, 0, GLint(s->h) - 1);
    w = std::min<GLsizei>(w, GLsizei(s->w) - x);
    h = std::min<GLsizei>(h, GLsizei(s->h) - y);
    uint32_t row = uint32_t(w) * 4;
    Alloc rb = g->readback.Get(row * uint32_t(h), 64);
    if (!rb) return;
    BeforeTransfer();
    DkImageView v = View(s);
    DkImageRect r{uint32_t(x), uint32_t(y), 0, uint32_t(w), uint32_t(h), 1};
    DkCopyBuf cb{rb.Gpu(), row, row * uint32_t(h)};
    dkCmdBufCopyImageToBuffer(Cmd(), &v, &r, &cb, 0);
    AfterTransfer(s);
    WaitFor(g->serial);
    dkMemBlockFlushCpuCache(rb.b->mb, rb.off, rb.size);
    const uint8_t* src = rb.Cpu();
    uint32_t out_row = AlignUp((g->pack_row ? uint32_t(g->pack_row) : uint32_t(w)) * 4, uint32_t(std::max(1, g->pack_align)));
    uint8_t* dst = static_cast<uint8_t*>(out);
    for (GLsizei yy = 0; yy < h; yy++) {
        const uint8_t* sp = src + size_t(yy) * row;
        uint8_t* dp = dst + size_t(yy) * out_row;
        if (depth && format == GL_DEPTH_STENCIL && type == GL_UNSIGNED_INT_24_8) {
            // S8Z24 in memory (stencil in the top byte) to GL's depth in the top 24 bits
            for (GLsizei i = 0; i < w; i++) {
                uint32_t raw;
                std::memcpy(&raw, sp + i * 4, 4);
                uint32_t o = (raw << 8) | (raw >> 24);
                std::memcpy(dp + i * 4, &o, 4);
            }
        } else if (!depth && (format == GL_RGBA) != (s->fmt.dk == DkImageFormat_RGBA8_Unorm)) {
            for (GLsizei i = 0; i < w; i++) {
                dp[i * 4 + 0] = sp[i * 4 + 2];
                dp[i * 4 + 1] = sp[i * 4 + 1];
                dp[i * 4 + 2] = sp[i * 4 + 0];
                dp[i * 4 + 3] = sp[i * 4 + 3];
            }
        } else {
            std::memcpy(dp, sp, row);
        }
    }
    g->readback.Put(rb);
}

void SamplerParam(SamplerParams& p, GLenum what, float f, GLint i) {
    switch (what) {
        case GL_TEXTURE_MIN_FILTER: p.min = GLenum(i); break;
        case GL_TEXTURE_MAG_FILTER: p.mag = GLenum(i); break;
        case GL_TEXTURE_WRAP_S: p.ws = GLenum(i); break;
        case GL_TEXTURE_WRAP_T: p.wt = GLenum(i); break;
        case GL_TEXTURE_WRAP_R: p.wr = GLenum(i); break;
        case GL_TEXTURE_MIN_LOD: p.lod_min = f; break;
        case GL_TEXTURE_MAX_LOD: p.lod_max = f; break;
        case GL_TEXTURE_LOD_BIAS: p.bias = f; break;
        case GL_TEXTURE_COMPARE_MODE: p.cmode = GLenum(i); break;
        case GL_TEXTURE_COMPARE_FUNC: p.cfunc = GLenum(i); break;
        case 0x84FE: p.aniso = f; break;  // GL_TEXTURE_MAX_ANISOTROPY
        default: break;
    }
}

void APIENTRY d_glSamplerParameteri(GLuint s, GLenum what, GLint v) {
    auto it = g->samplers.find(s);
    if (it != g->samplers.end()) SamplerParam(it->second, what, float(v), v);
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glSamplerParameterf(GLuint s, GLenum what, GLfloat v) {
    auto it = g->samplers.find(s);
    if (it != g->samplers.end()) SamplerParam(it->second, what, v, GLint(v));
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glSamplerParameterfv(GLuint s, GLenum what, const GLfloat* v) {
    auto it = g->samplers.find(s);
    if (it == g->samplers.end()) return;
    if (what == GL_TEXTURE_BORDER_COLOR) std::memcpy(it->second.border, v, sizeof(float) * 4);
    else SamplerParam(it->second, what, v[0], GLint(v[0]));
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glScissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    g->sc[0] = x, g->sc[1] = y, g->sc[2] = w, g->sc[3] = h;
    g->dirty |= Context::kDirtyScissor;
}

void APIENTRY d_glShaderSource(GLuint sh, GLsizei n, const GLchar* const* src, const GLint* len) {
    auto it = g->shaders.find(sh);
    if (it == g->shaders.end()) return;
    std::string s;
    for (GLsizei i = 0; i < n; i++) s += len && len[i] >= 0 ? std::string(src[i], size_t(len[i])) : std::string(src[i]);
    it->second.src = std::move(s);
}

void APIENTRY d_glStencilFunc(GLenum f, GLint ref, GLuint mask) {
    g->sfunc = f, g->sref = ref, g->sfmask = mask;
    g->dirty |= Context::kDirtyDepth | Context::kDirtyStencilRef;
}

void APIENTRY d_glStencilMask(GLuint m) {
    g->swmask = m;
    g->dirty |= Context::kDirtyStencilRef;
}

void APIENTRY d_glStencilOp(GLenum fail, GLenum zfail, GLenum pass) {
    g->sfail = fail, g->szfail = zfail, g->spass = pass;
    g->dirty |= Context::kDirtyDepth;
}

void APIENTRY d_glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint, GLenum format, GLenum, const void* data) {
    // GL_DEPTH_STENCIL data is not uploaded by the renderer (targets only); colour and float depth are
    TexImage(target, level, GLenum(internal), w, h, 1, format, data, 0);
}

void APIENTRY d_glTexImage3D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLsizei d, GLint, GLenum format, GLenum,
                             const void* data) {
    TexImage(target, level, GLenum(internal), w, h, d, format, data, 0);
}

void APIENTRY d_glTexParameteri(GLenum target, GLenum what, GLint v) {
    Texture* t = Bound(target);
    if (!t) return;
    if (what == GL_TEXTURE_BASE_LEVEL) t->base_level = v;
    else if (what == GL_TEXTURE_MAX_LEVEL) t->max_level = v, t->max_set = true;
    else SamplerParam(t->p, what, float(v), v);
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glTexStorage2D(GLenum target, GLsizei levels, GLenum internal, GLsizei w, GLsizei h) {
    Texture* t = Bound(target);
    if (!t) return;
    t->target = target;
    auto s = MakeStorage(target, FormatFor(internal), uint32_t(w), uint32_t(h), 1, uint32_t(levels));
    if (s) t->st = s;
    t->max_level = levels - 1;
    t->max_set = true;
    g->dirty |= Context::kDirtyTextures;
}

void APIENTRY d_glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum, const void* data) {
    uint32_t layer = 0;
    GLenum bind = target;
    if (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z) {
        layer = target - GL_TEXTURE_CUBE_MAP_POSITIVE_X;
        bind = GL_TEXTURE_CUBE_MAP;
    }
    Texture* t = Bound(bind);
    if (!t || !t->st || w <= 0 || h <= 0 || x < 0 || y < 0) return;
    Storage* s = t->st.get();
    if (uint32_t(level) >= s->levels) return;
    uint32_t lw = LevelSize(s->w, uint32_t(level)), lh = LevelSize(s->h, uint32_t(level));
    uint32_t uw = std::min<uint32_t>(uint32_t(w), lw - std::min<uint32_t>(uint32_t(x), lw));
    uint32_t uh = std::min<uint32_t>(uint32_t(h), lh - std::min<uint32_t>(uint32_t(y), lh));
    if (!uw || !uh) return;
    // the client's row length stays the full width it gave
    GLint row = g->unpack_row;
    if (!row && uw != uint32_t(w)) g->unpack_row = w;
    Upload(s, uint32_t(level), uint32_t(x), uint32_t(y), layer, uw, uh, 1, format, data, 0);
    g->unpack_row = row;
}

void APIENTRY d_glUniform1i(GLint loc, GLint v) {
    Program* p = Current();
    if (!p || loc < 0 || size_t(loc) >= p->meta.loose.size()) return;
    const dkglsl::Loose& l = p->meta.loose[size_t(loc)];
    if (l.integer) std::memcpy(&p->loose_data[l.offset], &v, 4);
    else {
        float f = float(v);
        std::memcpy(&p->loose_data[l.offset], &f, 4);
    }
    p->loose_dirty = true;
}

void APIENTRY d_glUniform4f(GLint loc, GLfloat a, GLfloat b, GLfloat c, GLfloat d) {
    Program* p = Current();
    if (!p || loc < 0 || size_t(loc) >= p->meta.loose.size()) return;
    const dkglsl::Loose& l = p->meta.loose[size_t(loc)];
    float v[4] = {a, b, c, d};
    std::memcpy(&p->loose_data[l.offset], v, std::min<size_t>(l.size, 16));
    p->loose_dirty = true;
}

void APIENTRY d_glUniformBlockBinding(GLuint, GLuint, GLuint) {}

void APIENTRY d_glUseProgram(GLuint p) {
    if (g->program != p) g->dirty |= Context::kDirtyShaders | Context::kDirtyUbo | Context::kDirtyTextures;
    g->program = p;
    if (Program* pr = Current()) pr->loose_dirty = true;
}

void APIENTRY d_glVertexAttrib4f(GLuint i, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    if (i >= kAttribs) return;
    g->attrib_value[i][0] = x, g->attrib_value[i][1] = y, g->attrib_value[i][2] = z, g->attrib_value[i][3] = w;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glVertexAttribBinding(GLuint i, GLuint binding) {
    if (i < kAttribs) Vao().a[i].binding = binding;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glVertexAttribFormat(GLuint i, GLint size, GLenum type, GLboolean norm, GLuint rel) {
    if (i >= kAttribs) return;
    VertexArray::Attrib& a = Vao().a[i];
    a.size = size, a.type = type, a.norm = norm, a.integer = false, a.rel = rel;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glVertexAttribIFormat(GLuint i, GLint size, GLenum type, GLuint rel) {
    if (i >= kAttribs) return;
    VertexArray::Attrib& a = Vao().a[i];
    a.size = size, a.type = type, a.norm = false, a.integer = true, a.rel = rel;
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glVertexAttribPointer(GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void* ptr) {
    if (i >= kAttribs) return;
    VertexArray& va = Vao();
    VertexArray::Attrib& a = va.a[i];
    a.size = size, a.type = type, a.norm = norm, a.integer = false, a.rel = 0, a.binding = i;
    GLsizei comp = type == GL_FLOAT || type == GL_INT || type == GL_UNSIGNED_INT ? 4 : type == GL_SHORT || type == GL_UNSIGNED_SHORT || type == GL_HALF_FLOAT ? 2 : 1;
    if (!stride) stride = (size == GL_BGRA ? 4 : size) * comp;
    va.b[i] = {g->array_buffer, GLintptr(reinterpret_cast<uintptr_t>(ptr)), stride};
    g->dirty |= Context::kDirtyVertex;
}

void APIENTRY d_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    g->vp[0] = x, g->vp[1] = y, g->vp[2] = w, g->vp[3] = h;
    g->dirty |= Context::kDirtyViewport;
}

// queries: GL has one active at a time per target
GLuint g_active_query[2] = {0, 0};

void APIENTRY d_glBeginQuery(GLenum target, GLuint id) {
    auto it = g->queries.find(id);
    if (it == g->queries.end()) it = g->queries.emplace(id, Query{}).first;
    Query& q = it->second;
    q.target = target;
    if (!q.mem) q.mem = g->readback.Get(32, 16);
    if (!q.mem) return;
    g_active_query[target == GL_TIME_ELAPSED ? 1 : 0] = id;
    if (target == GL_TIME_ELAPSED) {
        dkCmdBufReportCounter(Cmd(), DkCounter_Timestamp, q.mem.Gpu());
        return;
    }
    // the samples of the draws between begin and end: the counter at each end, subtracted
    Prepare(false);
    dkCmdBufReportCounter(Cmd(), DkCounter_SamplesPassed, q.mem.Gpu());
}

void APIENTRY d_glEndQuery(GLenum target) {
    GLuint id = g_active_query[target == GL_TIME_ELAPSED ? 1 : 0];
    auto it = g->queries.find(id);
    if (it == g->queries.end() || !it->second.mem) return;
    Query& q = it->second;
    dkCmdBufReportCounter(Cmd(), target == GL_TIME_ELAPSED ? DkCounter_Timestamp : DkCounter_SamplesPassed, q.mem.Gpu() + 16);
    q.serial = g->serial;
}

void DebugCallback(void*, const char* context, DkResult result, const char* message) {
    LOG_FIRST(32, "deko3d: %s: %s (result %d)", context ? context : "", message ? message : "", int(result));
}

struct Entry {
    const char* name;
    void* fn;
};

#define E(n) {#n, reinterpret_cast<void*>(&d_##n)}
const Entry kEntries[] = {
    E(glActiveTexture), E(glAttachShader), E(glBindBuffer), E(glBindBufferRange), E(glBindBufferBase),
    E(glBindFramebuffer), E(glBindSampler), E(glBindTexture), E(glBindVertexArray), E(glBindVertexBuffer),
    E(glBlendColor), E(glBlendEquation), E(glBlendFunc), E(glBlendFuncSeparate), E(glBlitFramebuffer),
    E(glBufferData), E(glBufferSubData), E(glBufferStorage), E(glGetBufferSubData), E(glCheckFramebufferStatus),
    E(glClear), E(glClearColor), E(glClearDepth), E(glClearStencil), E(glClientWaitSync), E(glColorMask),
    E(glCompileShader), E(glCompressedTexImage2D), E(glCompressedTexImage3D), E(glCopyImageSubData),
    E(glCreateProgram), E(glCreateShader), E(glCullFace), E(glDeleteBuffers), E(glDeleteFramebuffers),
    E(glDeleteProgram), E(glDeleteQueries), E(glDeleteSamplers), E(glDeleteShader), E(glDeleteSync),
    E(glDeleteTextures), E(glDepthFunc), E(glDepthMask), E(glDisable), E(glDisableVertexAttribArray),
    E(glDrawArrays), E(glDrawBuffer), E(glDrawElements), E(glDrawElementsBaseVertex), E(glEnable),
    E(glEnableVertexAttribArray), E(glFenceSync), E(glFinish), E(glFlush), E(glFramebufferTexture2D),
    E(glFrontFace), E(glGenBuffers), E(glGenFramebuffers), E(glGenerateMipmap), E(glGetFloatv), E(glGenQueries),
    E(glGenSamplers), E(glGenTextures), E(glGenVertexArrays), E(glGetError), E(glGetIntegerv),
    E(glGetProgramInfoLog), E(glGetProgramiv), E(glGetQueryObjectuiv), E(glGetShaderInfoLog), E(glGetShaderiv),
    E(glGetString), E(glGetStringi), E(glGetUniformBlockIndex), E(glGetUniformLocation), E(glLineWidth),
    E(glLinkProgram), E(glMapBufferRange), E(glPixelStorei), E(glPointSize), E(glPolygonMode), E(glPolygonOffset),
    E(glReadBuffer), E(glReadPixels), E(glSamplerParameterf), E(glSamplerParameterfv), E(glSamplerParameteri),
    E(glScissor), E(glShaderSource), E(glStencilFunc), E(glStencilMask), E(glStencilOp), E(glTexImage2D),
    E(glTexImage3D), E(glTexParameteri), E(glTexStorage2D), E(glTexSubImage2D), E(glUniform1i), E(glUniform4f),
    E(glUniformBlockBinding), E(glUnmapBuffer), E(glUseProgram), E(glVertexAttrib4f), E(glVertexAttribBinding),
    E(glVertexAttribFormat), E(glVertexAttribIFormat), E(glVertexAttribPointer), E(glViewport),
    E(glBeginQuery), E(glEndQuery),
};
#undef E

}  // namespace

bool Init(std::string& why) {
    if (g) return true;
    g = new Context();
    for (auto& v : g->attrib_value) v[0] = v[1] = v[2] = 0.0f, v[3] = 1.0f;
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    dm.cbDebug = DebugCallback;
    // GL's conventions: depth -1 to 1, the origin at the lower left (row 0 at the bottom), y up
    dm.flags = DkDeviceFlags_DepthMinusOneToOne | DkDeviceFlags_OriginLowerLeft | DkDeviceFlags_YAxisPointsUp;
    g->dev = dkDeviceCreate(&dm);
    if (!g->dev) {
        why = "no deko3d device";
        delete g;
        g = nullptr;
        return false;
    }
    const uint32_t cpu = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g->buffers.Init(g->dev, cpu, 16u << 20, 0, "buffers");
    g->images.Init(g->dev, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, 32u << 20, 0, "images");
    g->code.Init(g->dev, cpu | DkMemBlockFlags_Code, 4u << 20, DK_SHADER_CODE_UNUSABLE_SIZE, "shader code");
    g->staging.Init(g->dev, cpu, 16u << 20, 0, "uploads");
    g->readback.Init(g->dev, DkMemBlockFlags_CpuCached | DkMemBlockFlags_GpuCached, 8u << 20, 0, "read-backs");
    g->cmdmem.Init(g->dev, cpu, 8u << 20, 0, "commands");

    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, g->dev);
    qm.flags = DkQueueFlags_Graphics | DkQueueFlags_HighPrio | DkQueueFlags_DisableZcull;
    qm.commandMemorySize = 4u << 20;
    qm.flushThreshold = 512u << 10;
    g->queue = dkQueueCreate(&qm);
    if (!g->queue) {
        why = "no deko3d queue";
        Shutdown();
        return false;
    }
    DkCmdBufMaker cm;
    dkCmdBufMakerDefaults(&cm, g->dev);
    cm.cbAddMem = AddCmdMemory;
    g->cmd = dkCmdBufCreate(&cm);

    // descriptors
    g->descs = g->buffers.Get(kImageDescs * sizeof(DkImageDescriptor) + kSamplerDescs * sizeof(DkSamplerDescriptor), DK_IMAGE_DESCRIPTOR_ALIGNMENT);
    if (!g->descs) {
        why = "no memory for descriptors";
        Shutdown();
        return false;
    }
    std::memset(g->descs.Cpu(), 0, g->descs.size);
    g->image_descs = reinterpret_cast<DkImageDescriptor*>(g->descs.Cpu());
    g->sampler_descs = reinterpret_cast<DkSamplerDescriptor*>(g->descs.Cpu() + kImageDescs * sizeof(DkImageDescriptor));
    for (uint32_t i = kImageDescs; i-- > 1;) g->free_image_descs.push_back(i);  // 0 stays empty
    g->null_texture = MakeStorage(GL_TEXTURE_2D, FormatFor(GL_RGBA8), 1, 1, 1, 1);
    if (g->null_texture) {
        const uint32_t black = 0xFF000000u;
        Upload(g->null_texture.get(), 0, 0, 0, 0, 1, 1, 1, GL_BGRA, &black, 0);
    }

    // the swapchain: three 1280x720 images, the window's framebuffer
    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm, g->dev);
    lm.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_Usage2DEngine;
    lm.format = DkImageFormat_RGBA8_Unorm;
    lm.dimensions[0] = kWidth;
    lm.dimensions[1] = kHeight;
    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &lm);
    uint64_t size = dkImageLayoutGetSize(&layout);
    uint32_t align = dkImageLayoutGetAlignment(&layout);
    size = (size + align - 1) / align * align;
    g->swap_mem = g->images.Get(uint32_t(size * kSwapImages), align);
    if (!g->swap_mem) {
        why = "no memory for the swapchain";
        Shutdown();
        return false;
    }
    const DkImage* imgs[kSwapImages];
    for (uint32_t i = 0; i < kSwapImages; i++) {
        auto s = std::make_shared<Storage>();
        s->present = true;
        s->layout = layout;
        s->fmt = {DkImageFormat_RGBA8_Unorm, 4, false, false, false};
        s->w = kWidth;
        s->h = kHeight;
        dkImageInitialize(&s->image, &layout, g->swap_mem.b->mb, g->swap_mem.off + uint32_t(size) * i);
        imgs[i] = &s->image;
        g->swap[i] = s;
    }
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm, g->dev, nwindowGetDefault(), imgs, kSwapImages);
    g->swapchain = dkSwapchainCreate(&sm);
    if (!g->swapchain) {
        why = "no swapchain";
        Shutdown();
        return false;
    }
    why = "deko3d";
    LOGI("deko3d: device, queue and swapchain ready (%ux%u, %u images)", kWidth, kHeight, kSwapImages);
    return true;
}

void* GetProcAddress(const char* name) {
    for (const Entry& e : kEntries)
        if (!std::strcmp(e.name, name)) return e.fn;
    return nullptr;
}

void SwapBuffers() {
    if (!g) return;
    WindowImage();  // a frame that drew nothing on the window still shows one
    Submit();
    if (g->slot >= 0 && !Broken()) dkQueuePresentImage(g->queue, g->swapchain, g->slot);
    g->slot = -1;
    g->dirty |= Context::kDirtyTargets;
    FlushCache(false);
    static uint64_t frames = 0;
    if (++frames % 1800 == 0)
        LOGI("deko3d: %llu frames, memory: images %llu MB, buffers %llu MB, uploads %llu MB, programs %llu compiled, %llu cached",
             (unsigned long long)frames, (unsigned long long)(g->images.Total() >> 20), (unsigned long long)(g->buffers.Total() >> 20),
             (unsigned long long)(g->staging.Total() >> 20), (unsigned long long)g->compiled, (unsigned long long)g->cached);
}

void SwapInterval(uint32_t blanks) {
    if (g && g->swapchain) dkSwapchainSetSwapInterval(g->swapchain, blanks);
}

void SetShaderCache(const std::string& path) {
    if (g) g->cache_path = path;
}

bool Failed() { return g && g->failed; }

void Shutdown() {
    if (!g) return;
    if (g->queue) Idle();
    FlushCache(true);
    g->programs.clear();
    g->textures.clear();
    g->null_texture.reset();
    if (g->swapchain) dkSwapchainDestroy(g->swapchain);
    for (auto& s : g->swap) s.reset();
    Poll();
    if (g->cmd) dkCmdBufDestroy(g->cmd);
    if (g->queue) dkQueueDestroy(g->queue);
    // the heaps' blocks go with the device
    if (g->dev) dkDeviceDestroy(g->dev);
    Context* c = g;
    g = nullptr;
    delete c;
}

}  // namespace dkgl
