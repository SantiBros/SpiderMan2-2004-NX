#include "game/gamevars.h"

#include <cstring>

#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace sm2::gv {

namespace {

constexpr uint32_t kLists[] = {0x004FE5B8u, 0x004FE5BCu};
constexpr uint32_t kMaxEntries = 65536;

// a guest address that holds something: the tables live in the game's heap
bool Readable(uint32_t va) { return va && mem::IsCommitted(va); }

const char* Str(uint32_t va) { return Readable(va) ? static_cast<const char*>(kernel::HostPtr(va)) : nullptr; }

}  // namespace

bool Get(const char* name, float& value) {
    for (uint32_t list : kLists) {
        uint32_t table = Readable(list) ? kernel::R32(list) : 0;
        if (!Readable(table)) continue;
        uint32_t entries = kernel::R32(table + 0x0C), count = kernel::R32(table + 0x10);
        if (!Readable(entries) || !count || count > kMaxEntries) continue;
        // sorted by name, as the game's own lookup has it
        uint32_t lo = 0, hi = count;
        while (lo < hi) {
            uint32_t mid = (lo + hi) / 2;
            const char* s = Str(kernel::R32(entries + mid * 8));
            if (!s) break;
            int c = std::strcmp(s, name);
            if (c == 0) {
                uint32_t at = kernel::R32(entries + mid * 8 + 4);
                if (!Readable(at)) return false;
                std::memcpy(&value, kernel::HostPtr(at), 4);
                return true;
            }
            if (c < 0) lo = mid + 1;
            else hi = mid;
        }
    }
    return false;
}

std::vector<std::pair<std::string, float>> All() {
    std::vector<std::pair<std::string, float>> out;
    for (uint32_t list : kLists) {
        uint32_t table = Readable(list) ? kernel::R32(list) : 0;
        if (!Readable(table)) continue;
        uint32_t entries = kernel::R32(table + 0x0C), count = kernel::R32(table + 0x10);
        if (!Readable(entries) || count > kMaxEntries) continue;
        for (uint32_t i = 0; i < count; i++) {
            const char* s = Str(kernel::R32(entries + i * 8));
            uint32_t at = kernel::R32(entries + i * 8 + 4);
            float v = 0;
            if (Readable(at)) std::memcpy(&v, kernel::HostPtr(at), 4);
            out.push_back({s ? s : "?", v});
        }
    }
    return out;
}

}  // namespace sm2::gv
