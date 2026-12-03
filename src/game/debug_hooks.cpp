// Spider-Man 2 hooks that only log, for finding things in the test build (not the Switch's): each one off unless its
// variable is set.
#if !defined(__SWITCH__)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

X86_EXTERN_FUNC(__imp__sub_00397CB4);

// RANDLOG=N: the first N values the C library's rand() gives, with the caller and the thread's seed
X86_FUNC(sub_00397CB4) {
    static const long n = std::getenv("RANDLOG") ? std::atol(std::getenv("RANDLOG")) : 0;
    static long logged = 0;
    uint32_t from = X86_MEM32(ctx.esp);
    __imp__sub_00397CB4(ctx, base);
    if (logged < n) {
        logged++;
        LOGI("rand: %u from %08X", ctx.eax, from);
    }
}

X86_EXTERN_FUNC(__imp__sub_00397162);

// FMODCHECK=N: the first N results of the C library's x87 fmod (_CIfmod), against the host's
X86_FUNC(sub_00397162) {
    static const long n = std::getenv("FMODCHECK") ? std::atol(std::getenv("FMODCHECK")) : 0;
    static long logged = 0;
    double x = X87_ST(1), y = X87_ST(0);
    uint32_t from = X86_MEM32(ctx.esp);
    __imp__sub_00397162(ctx, base);
    if (logged < n) {
        logged++;
        LOGI("fmod: %g %g -> %g (host %g) from %08X", x, y, X87_ST(0), std::fmod(x, y), from);
    }
}

// RUMBLETRACE=N: the first N starts and updates of the game's rumble effects (0x002BCFC0 starts one at a strength,
// 0x002BD0D0 and 0x002BD1C0 update or shape it), with the caller, the strength asked and the effect's on flag
#define SM2_RUMBLE_TRACE(addr, label)                                                                                \
    X86_EXTERN_FUNC(__imp__sub_##addr);                                                                            \
    X86_FUNC(sub_##addr) {                                                                                         \
        static const long n = std::getenv("RUMBLETRACE") ? std::atol(std::getenv("RUMBLETRACE")) : 0;             \
        static long logged = 0;                                                                                    \
        if (logged < n) {                                                                                          \
            logged++;                                                                                              \
            float v;                                                                                               \
            std::memcpy(&v, &X86_MEM32(ctx.esp + 4), 4);                                                           \
            LOGI("rumble effect %s: %08X strength %.3f on %u from %08X", label, ctx.ecx, v, X86_MEM8(ctx.ecx + 0x5C), \
                 X86_MEM32(ctx.esp));                                                                              \
        }                                                                                                          \
        __imp__sub_##addr(ctx, base);                                                                              \
    }
SM2_RUMBLE_TRACE(002BCFC0, "start")
SM2_RUMBLE_TRACE(002BD0D0, "update")
SM2_RUMBLE_TRACE(002BD1C0, "shape")

X86_EXTERN_FUNC(__imp__sub_0028E810);

// RUMBLETEST=N: at an open pad's Nth update (0x0028E810, each pad each frame) the pad's own SetVibration(1.0)
// (0x00287900, the call the game's rumble effects end in), at N+120 SetVibration(0); with the player's rumble effect
// and its on flag. RUMBLELOG=1 shows what reaches the host.
X86_FUNC(sub_0028E810) {
    static const long n = std::getenv("RUMBLETEST") ? std::atol(std::getenv("RUMBLETEST")) : 0;
    static long calls = 0;
    uint32_t pad = ctx.ecx;
    __imp__sub_0028E810(ctx, base);
    if (!n || !X86_MEM32(pad + 0x50)) return;  // only a pad that is open
    calls++;
    if (calls != n && calls != n + 120) return;
    uint32_t player = X86_MEM32(0x501124), effect = player ? X86_MEM32(player + 4) : 0;
    LOGI("rumble test: pad %08X motors %u %u, player %08X effect %08X on %u", pad, X86_MEM16(pad + 0x49),
         X86_MEM16(pad + 0x4B), player, effect, effect ? X86_MEM8(effect + 0x5C) : 0);
    X86Context saved = ctx;
    float v = calls == n ? 1.0f : 0.0f;
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    ctx.ecx = pad;
    kernel::CallGuest(ctx, 0x287900, {bits});
    ctx = saved;
}

// a file "liststack" in the run folder: the next 1500 quads (0x0034CD10) and strings (0x00351010) put on the render
// list, each with the game code addresses on the stack (its callers), into liststack.txt; for finding who draws what
namespace {
void ListStack(X86Context& ctx, const char* kind) {
    static long left = 0;
    static uint32_t polls = 0;
    if (!left && (++polls & 255) == 0) {
        if (FILE* f = std::fopen("liststack", "rb")) {
            std::fclose(f);
            std::remove("liststack");
            left = 1500;
        }
    }
    if (!left) return;
    left--;
    static FILE* out = std::fopen("liststack.txt", "a");
    if (!out) return;
    std::fprintf(out, "%s", kind);
    int found = 0;
    for (uint32_t i = 0; i < 400 && found < 14; i++) {
        uint32_t at = ctx.esp + i * 4;
        if (!mem::IsCommitted(at)) break;
        uint32_t v = kernel::R32(at);
        if (v >= 0x11000 && v < 0x3BE8A0) std::fprintf(out, " %X", v), found++;
    }
    std::fprintf(out, "\n");
    if (!left) std::fflush(out);
}
}  // namespace

X86_EXTERN_FUNC(__imp__sub_0034CD10);
X86_FUNC(sub_0034CD10) {
    ListStack(ctx, "quad");
    __imp__sub_0034CD10(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_00351010);
X86_FUNC(sub_00351010) {
    ListStack(ctx, "text");
    __imp__sub_00351010(ctx, base);
}

// a file "viewlog" in the run folder: the next 120 world-to-view matrices set (0x00343EF0, the matrix itself;
// 0x00343F20, a camera's matrix it inverts), each with its callers and the matrix's rows, into viewlog.txt
namespace {
void ViewLog(X86Context& ctx, const char* kind) {
    static long left = 0;
    static uint32_t polls = 0;
    if (!left && (++polls & 63) == 0) {
        if (FILE* f = std::fopen("viewlog", "rb")) {
            std::fclose(f);
            std::remove("viewlog");
            left = 120;
        }
    }
    if (!left) return;
    left--;
    static FILE* out = std::fopen("viewlog.txt", "a");
    if (!out) return;
    uint32_t m = kernel::R32(ctx.esp + 4);
    std::fprintf(out, "%s m %08X cam %08X:", kind, m, kernel::R32(0x4F9B14));
    int found = 0;
    for (uint32_t i = 0; i < 300 && found < 8; i++) {
        uint32_t at = ctx.esp + i * 4;
        if (!mem::IsCommitted(at)) break;
        uint32_t v = kernel::R32(at);
        if (v >= 0x11000 && v < 0x3BE8A0) std::fprintf(out, " %X", v), found++;
    }
    if (m && mem::IsCommitted(m))
        for (int r = 0; r < 4; r++) {
            float f[4];
            std::memcpy(f, kernel::HostPtr(m + uint32_t(r) * 16), 16);
            std::fprintf(out, " | %.3f %.3f %.3f %.3f", f[0], f[1], f[2], f[3]);
        }
    std::fprintf(out, "\n");
    if (!left) std::fflush(out);
}
}  // namespace

X86_EXTERN_FUNC(__imp__sub_00343EF0);
X86_FUNC(sub_00343EF0) {
    ViewLog(ctx, "w2v");
    __imp__sub_00343EF0(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_00343F20);
X86_FUNC(sub_00343F20) {
    ViewLog(ctx, "cam");
    __imp__sub_00343F20(ctx, base);
}

#endif  // !__SWITCH__
