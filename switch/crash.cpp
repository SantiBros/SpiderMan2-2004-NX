// What a crash leaves behind on the SD card: logs/crash.txt with the exception, the registers, the program counter
// as an offset into the .nro (the build's SpiderMan2Xbox.map names it) and return addresses found on the stack.
// Uncaught C++ exceptions are written there too, and the ends libnx, deko3d and Mesa make on their own (an error code
// such as 2345-0008 on the screen, nothing in the log): who called them, and the return addresses on the stack.
// After the dump the process ends as it would have (svcBreak, or the error screen).
#include <switch.h>

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <typeinfo>

#include "core/log.h"
#include "kernel/kernel.h"

extern "C" {
alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
void __libnx_exception_handler(ThreadExceptionDump* ctx);
void diagAbortWithResult(Result res);
void __wrap_fatalThrow(Result err);
void __real_fatalThrow(Result err);
extern char _start;   // the module's first byte (libnx crt0)
extern char __end__;  // its end (linker script)
}

namespace {

char g_buf[16384];
size_t g_len = 0;

void Put(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Put(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(g_buf + g_len, sizeof(g_buf) - g_len, fmt, ap);
    va_end(ap);
    if (n > 0) g_len = std::min(sizeof(g_buf) - 1, g_len + size_t(n));
}

size_t g_logged = 0;  // how much of g_buf is in the run's log already

void Save() {
    // the lines the watch thread had not written yet, then the crash, by the log's descriptor: the crashing thread may
    // hold the log's or a stdio lock
    logx::CrashFlush();
    int log = logx::Descriptor();
    if (log >= 0 && g_len > g_logged) {
        write(log, g_buf + g_logged, g_len - g_logged);
        fsync(log);
        g_logged = g_len;
    }
    int fd = open("logs/crash.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        write(fd, g_buf, g_len);
        fsync(fd);
        close(fd);
    }
}

const char* Desc(u32 d) {
    switch (d) {
        case ThreadExceptionDesc_InstructionAbort: return "instruction abort";
        case ThreadExceptionDesc_MisalignedPC: return "misaligned PC";
        case ThreadExceptionDesc_MisalignedSP: return "misaligned SP";
        case ThreadExceptionDesc_SError: return "SError";
        case ThreadExceptionDesc_BadSVC: return "bad SVC";
        case ThreadExceptionDesc_Trap: return "trap (undefined instruction)";
        case ThreadExceptionDesc_Other: return "data abort or other";
        default: return "unknown";
    }
}

[[noreturn]] void Terminate() {
    g_len = g_logged = 0;
    Put("Spider-Man 2 (Xbox) test: uncaught C++ exception");
    if (std::exception_ptr e = std::current_exception()) {
        try {
            std::rethrow_exception(e);
        } catch (const std::exception& x) {
            Put(": %s (%s)", x.what(), typeid(x).name());
        } catch (...) {
            Put(" of another type");
        }
    }
    Put("\nlog: %s\n", logx::Path().c_str());
    Save();
    LOGE("terminate: uncaught exception, see logs/crash.txt");
    logx::Sync();
    std::abort();
}

// a libnx, deko3d or Mesa end: the code as the error screen shows it, the caller and the return addresses on the stack
void Ending(const char* how, Result rc, uintptr_t caller, const void* frame) {
    uintptr_t lo = uintptr_t(&_start), hi = uintptr_t(&__end__);
    auto off = [&](uint64_t a) -> long long { return a >= lo && a < hi ? (long long)(a - lo) : -1; };
    g_len = g_logged = 0;
    Put("Spider-Man 2 (Xbox) test: %s with %04u-%04u (%08X), called from offset %llX\n", how,
        unsigned(2000 + R_MODULE(rc)), unsigned(R_DESCRIPTION(rc)), unsigned(rc), off(caller));
    if (kernel::Thread* t = kernel::Current()) Put("guest thread %u\n", t->id);
    Put("log: %s\n", logx::Path().c_str());
    Save();
    Put("stack:");
    int found = 0;
    const uint64_t* sp = reinterpret_cast<const uint64_t*>(uintptr_t(frame) & ~7ull);
    // up to the end of the stack's mapping, never past it
    MemoryInfo mi = {};
    u32 page = 0;
    size_t words = 4096;
    if (R_SUCCEEDED(svcQueryMemory(&mi, &page, uintptr_t(sp))))
        words = std::min<size_t>(words, (mi.addr + mi.size - uintptr_t(sp)) / 8);
    for (size_t i = 0; i < words && found < 48; i++) {
        uint64_t v = sp[i];
        if (v >= lo + 0x80 && v < hi && !(v & 3)) {
            Put("%s%llX", found % 8 ? " " : "\n  ", off(v));
            found++;
        }
    }
    Put("\n");
    Save();
}

const bool g_installed = [] {
    std::set_terminate(Terminate);
    return true;
}();

}  // namespace

// libnx's own is weak: its ends (a HID or thread call made too early or too late...) and deko3d's come here
extern "C" void diagAbortWithResult(Result res) {
    Ending("libnx stopped the port", res, uintptr_t(__builtin_return_address(0)), __builtin_frame_address(0));
    svcBreak(BreakReason_Panic, uintptr_t(&res), sizeof(res));
    __builtin_unreachable();
}

// Mesa's EGL ends with fatalThrow when the window refuses a picture (linked with --wrap=fatalThrow)
extern "C" void __wrap_fatalThrow(Result err) {
    Ending("the error screen was called", err, uintptr_t(__builtin_return_address(0)), __builtin_frame_address(0));
    __real_fatalThrow(err);
    __builtin_unreachable();
}

extern "C" void __libnx_exception_handler(ThreadExceptionDump* ctx) {
    uintptr_t lo = uintptr_t(&_start), hi = uintptr_t(&__end__);
    auto off = [&](uint64_t a) -> long long { return a >= lo && a < hi ? (long long)(a - lo) : -1; };
    g_len = g_logged = 0;
    Put("Spider-Man 2 (Xbox) test: crash, %s (desc %X, esr %08X)\n", Desc(ctx->error_desc), ctx->error_desc, ctx->esr);
    Put("module %016lX..%016lX\n", (unsigned long)lo, (unsigned long)hi);
    Put("pc  %016lX  offset %llX\n", (unsigned long)ctx->pc.x, off(ctx->pc.x));
    Put("lr  %016lX  offset %llX\n", (unsigned long)ctx->lr.x, off(ctx->lr.x));
    Put("sp  %016lX  far %016lX\n", (unsigned long)ctx->sp.x, (unsigned long)ctx->far.x);
    for (int i = 0; i < 29; i++) Put("x%-2d %016lX%s", i, (unsigned long)ctx->cpu_gprs[i].x, i % 4 == 3 ? "\n" : "  ");
    Put("\nfp  %016lX\n", (unsigned long)ctx->fp.x);
    if (kernel::Thread* t = kernel::Current()) {
        const char* call = t->call.load(std::memory_order_relaxed);
        Put("guest thread %u in %s, icall %08X esp %08X\n", t->id, call ? call : "game code",
            t->ctx ? t->ctx->last_icall : 0, t->ctx ? t->ctx->esp : 0);
    }
    Put("log: %s\n", logx::Path().c_str());
    Save();  // before the stack walk, which could fault past the stack's end
    // return addresses into the module among the stack's first 64 KB
    Put("stack:");
    int found = 0;
    const uint64_t* s = reinterpret_cast<const uint64_t*>(ctx->sp.x & ~7ull);
    for (int i = 0; i < 8192 && found < 48; i++) {
        uint64_t v = s[i];
        if (v >= lo + 0x80 && v < hi && !(v & 3)) {
            Put("%s%llX", found % 8 ? " " : "\n  ", off(v));
            found++;
        }
    }
    Put("\n");
    Save();
}
