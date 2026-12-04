// Save states (states.h). Spider-Man is the game's HERO entity, found from the world's pointer to it ([0x00601DEC]):
// its vtable 0x00467BF0, its name "HERO" at +0x10. At +0x0C its po (position and orientation): a 4x4 matrix of
// rows right, up, forward, position (y up), the one the game moves him by, which his skeleton's bones, the camera
// and the collision follow; a copy of it at [+0xB0], and his last position at +0xC0. A state keeps that matrix and the
// camera's (the current camera's view to world, features.cpp); loading writes the matrix back into the three, and the
// game's own moving and falling go on from there. Found in the test builds' memory dumps: the HERO entity's po moved
// with him as he walked and turned.
#include "game/states.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <sys/stat.h>
#include <vector>

#include "core/log.h"
#include "game/features.h"
#include "game/gamevars.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace sm2::states {

namespace {

constexpr uint32_t kHeroPtr = 0x00601DEC;   // the world's HERO entity
constexpr uint32_t kHeroVtable = 0x00467BF0;
constexpr uint32_t kName = 0x10;            // the entity's name
constexpr uint32_t kPo = 0x0C;              // -> its po matrix
constexpr uint32_t kLastPos = 0xC0;         // his last position (3 floats)
constexpr uint32_t kCamYaw = 0x6AF8;        // the way the chase camera looks (an angle, twice)
constexpr uint32_t kCurCamera = 0x004F9B14; // the camera drawn from: +4 -> its matrices, view to world at +0x80

// the file: "SM2S", the format's version, then the fields below, little-endian
constexpr uint32_t kMagic = 0x53324D53, kVersion = 1;
struct File {
    uint32_t magic, version;
    int64_t when;
    int32_t chapter;
    float percent;
    float po[16];      // Spider-Man's
    float camera[16];  // the camera's view to world
};

std::string g_dir = "states";
std::mutex g_lock;
std::atomic<int> g_request{0};  // +slot save, -slot load
std::atomic<int> g_result{int(Result::None)}, g_result_slot{0};

bool Readable(uint32_t va, uint32_t len = 4) {
    if (!va) return false;
    for (uint32_t p = va & ~4095u; p < va + len; p += 4096)
        if (!mem::IsCommitted(p)) return false;
    return true;
}

// the HERO entity, or 0
uint32_t Hero() {
    if (!Readable(kHeroPtr)) return 0;
    uint32_t hero = kernel::R32(kHeroPtr);
    if (!Readable(hero, 0xD0) || kernel::R32(hero) != kHeroVtable) return 0;
    if (std::memcmp(kernel::HostPtr(hero + kName), "HERO", 5) != 0) return 0;
    uint32_t po = kernel::R32(hero + kPo);
    return Readable(po, 64) ? hero : 0;
}

std::string Path(int slot) { return g_dir + "/slot" + std::to_string(slot) + ".sm2s"; }

bool ReadFile(int slot, File& f) {
    FILE* in = std::fopen(Path(slot).c_str(), "rb");
    if (!in) return false;
    bool ok = std::fread(&f, sizeof f, 1, in) == 1;
    std::fclose(in);
    return ok;
}

float Gv(const char* name) {
    float v = 0;
    return gv::Get(name, v) ? v : 0.0f;
}

void Finish(Result r, int slot) {
    g_result_slot.store(slot);
    g_result.store(int(r));
}

float Heading(const float* m);

void Save(int slot) {
    uint32_t hero = Hero();
    if (!hero || !InPlay()) return Finish(Result::NotInPlay, slot);
    File f{};
    f.magic = kMagic;
    f.version = kVersion;
    f.when = int64_t(std::time(nullptr));
    f.chapter = int32_t(Gv("gv_num_current_story"));
    f.percent = Gv("gv_percent_total_complete");
    std::memcpy(f.po, kernel::HostPtr(kernel::R32(hero + kPo)), 64);
    uint32_t cam = Readable(kCurCamera) ? kernel::R32(kCurCamera) : 0;
    uint32_t block = Readable(cam + 4) ? kernel::R32(cam + 4) : 0;
    if (Readable(block + 0x80, 64)) std::memcpy(f.camera, kernel::HostPtr(block + 0x80), 64);
    mkdir(g_dir.c_str(), 0777);
    const std::string path = Path(slot), tmp = path + ".new";
    FILE* out = std::fopen(tmp.c_str(), "wb");
    bool ok = out && std::fwrite(&f, sizeof f, 1, out) == 1;
    if (out) ok = std::fclose(out) == 0 && ok;
    if (ok) {
        std::remove(path.c_str());
        ok = std::rename(tmp.c_str(), path.c_str()) == 0;
    }
    if (!ok) {
        std::remove(tmp.c_str());
        LOGW("states: slot %d could not be written to %s", slot, path.c_str());
        return Finish(Result::Failed, slot);
    }
    LOGI("states: slot %d saved: chapter %d, Spider-Man at %.2f %.2f %.2f facing %.3f", slot, f.chapter, f.po[12], f.po[13], f.po[14],
         Heading(f.po));
    Finish(Result::Saved, slot);
}

// every copy of the position old[12..14] in the game's memory (to within tol: 0, exactly) moved as now[12..14] is
// from it; a matrix with old's facing (the three rows before) gets now's
int MoveCopies(const float* old, const float* now, float tol = 0) {
    uint32_t key[3];
    std::memcpy(key, &old[12], 12);
    const float d[3] = {now[12] - old[12], now[13] - old[13], now[14] - old[14]};
    int n = 0;
    for (uint32_t base : {0x00010000u, 0x80000000u}) {
        const uint32_t end = base == 0x80000000u ? 0x84000000u : 0x04000000u;
        for (uint32_t page = base; page < end; page += 4096) {
            if (!mem::IsCommitted(page)) continue;
            uint32_t* w = static_cast<uint32_t*>(kernel::HostPtr(page));
            for (uint32_t i = 0; i < 1024; i++) {
                const uint32_t va = page + i * 4;
                float at[3];
                if (tol == 0) {
                    if (w[i] != key[0]) continue;
                    if (!Readable(va, 12) || kernel::R32(va + 4) != key[1] || kernel::R32(va + 8) != key[2]) continue;
                } else {
                    std::memcpy(&at[0], &w[i], 4);
                    if (!(std::fabs(at[0] - old[12]) <= tol) || !Readable(va, 12)) continue;
                    std::memcpy(at, kernel::HostPtr(va), 12);
                    if (!(std::fabs(at[1] - old[13]) <= tol) || !(std::fabs(at[2] - old[14]) <= tol)) continue;
                }
                if (tol == 0) {
                    std::memcpy(kernel::HostPtr(va), &now[12], 12);
                } else {
                    for (int k = 0; k < 3; k++) at[k] += d[k];
                    std::memcpy(kernel::HostPtr(va), at, 12);
                }
                // a matrix: the rows before are its facing
                if (va >= 48 && Readable(va - 48, 48) && std::memcmp(kernel::HostPtr(va - 48), old, 12) == 0 &&
                    std::memcmp(static_cast<uint8_t*>(kernel::HostPtr(va - 48)) + 16, old + 4, 12) == 0 &&
                    std::memcmp(static_cast<uint8_t*>(kernel::HostPtr(va - 48)) + 32, old + 8, 12) == 0) {
                    for (int r = 0; r < 3; r++) std::memcpy(static_cast<uint8_t*>(kernel::HostPtr(va - 48)) + 16 * r, now + 4 * r, 12);
                }
#if !defined(__SWITCH__)
                LOGI("states: moved the copy at %08X", va);
#endif
                n++;
                i += 2;
            }
        }
    }
    return n;
}

// his heading: the game keeps the way he faces as an angle too (atan2 of his forward's x and z, twice in a row, in his
// entity's memory), and turns his po back to it each frame; each such pair is turned from his old facing to the
// saved one, on the branch it was kept on
float Heading(const float* m) { return std::atan2(m[8], m[10]); }
// an angle to -pi..pi (any float: memory is read as angles)
float Wrap(float a) {
    if (!std::isfinite(a) || std::fabs(a) > 1000.0f) return 1000.0f;
    a = std::fmod(a + 3.14159265f, 6.28318531f);
    if (a < 0) a += 6.28318531f;
    return a - 3.14159265f;
}
// the angles in [base, end) kept as such a pair within tol of h0, turned by turn; skips and adds to done
int TurnPairs(uint32_t base, uint32_t end, float h0, float turn, float tol, std::vector<uint32_t>& done) {
    int n = 0;
    for (uint32_t va = base; va + 8 <= end; va += 4) {
        if ((va & 4095) == 0 && !Readable(va, 8)) {
            va += 4092;
            continue;
        }
        if (!Readable(va, 8)) continue;
        float a, b;
        std::memcpy(&a, kernel::HostPtr(va), 4);
        std::memcpy(&b, kernel::HostPtr(va + 4), 4);
        if (a != b || !std::isfinite(a) || std::fabs(Wrap(a - h0)) > tol) continue;
        if (std::find(done.begin(), done.end(), va) != done.end()) continue;
        const float v = a + turn;
        std::memcpy(kernel::HostPtr(va), &v, 4);
        std::memcpy(kernel::HostPtr(va + 4), &v, 4);
        done.push_back(va);
#if !defined(__SWITCH__)
        LOGI("states: turned the angle at %08X (%+d) from %.4f by %.4f", va, int(va - base), a, turn);
#endif
        n++;
        va += 4;
    }
    return n;
}

void Load(int slot) {
    File f{};
    if (!ReadFile(slot, f)) return Finish(Result::Empty, slot);
    if (f.magic != kMagic || f.version != kVersion) return Finish(Result::Incompatible, slot);
    uint32_t hero = Hero();
    if (!hero || !InPlay()) return Finish(Result::NotInPlay, slot);
    if (int32_t(Gv("gv_num_current_story")) != f.chapter) return Finish(Result::OtherChapter, slot);
    // a matrix that isn't one (a damaged file) is not put in
    for (float v : f.po)
        if (!std::isfinite(v) || std::fabs(v) > 1e5f) return Finish(Result::Incompatible, slot);
    uint32_t po = kernel::R32(hero + kPo);
    float old[16];
    std::memcpy(old, kernel::HostPtr(po), 64);
    // the chase camera keeps the way it looks as such a pair of angles too, in the HERO's memory (at +0x6AF8, his own
    // at +0x6B18): turned from where it looks to where it looked, found by its place, as it may look the way he faces
    uint32_t cam = Readable(kCurCamera) ? kernel::R32(kCurCamera) : 0;
    uint32_t block = Readable(cam + 4) ? kernel::R32(cam + 4) : 0;
    bool camera_saved = false;
    for (float v : f.camera) camera_saved |= v != 0.0f;
    camera_saved = camera_saved && Readable(block + 0x80, 64);
    float now_cam[16] = {};
    if (camera_saved) std::memcpy(now_cam, kernel::HostPtr(block + 0x80), 64);
    std::vector<uint32_t> done;
    const int cam_turned =
        camera_saved ? TurnPairs(hero + kCamYaw, hero + kCamYaw + 8, Heading(now_cam), Wrap(Heading(f.camera) - Heading(now_cam)), 0.02f, done) : 0;
    const int turned = TurnPairs(hero, hero + 0x9000, Heading(old), Wrap(Heading(f.po) - Heading(old)), 0.002f, done);
    // where he is is kept in more places than his po (his collision, his physics, the respawn point, the frame's
    // copies), each the same 12 bytes: every exact copy of his position is moved, and where it ends a matrix with his
    // facing, the facing too. Twelve bytes that match by chance don't happen
    const int moved = MoveCopies(old, f.po);
    std::memcpy(kernel::HostPtr(po), f.po, 64);
    std::memcpy(kernel::HostPtr(hero + kLastPos), &f.po[12], 12);
    // the camera the same way, from where it is to where it was: its view to world, the chase camera's own place
    // (which it goes on from, else it would look at him from where it was) and the frame's copies, some of which are
    // worked out apart and differ in the last bits: within 2 mm
    const int cam_moved = camera_saved ? MoveCopies(now_cam, f.camera, 0.002f) : 0;
    LOGI("states: slot %d loaded: Spider-Man from %.2f %.2f %.2f to %.2f %.2f %.2f (%d copies, %d headings, the camera's %d and %d)",
         slot, old[12], old[13], old[14], f.po[12], f.po[13], f.po[14], moved, turned, cam_moved, cam_turned);
    Finish(Result::Loaded, slot);
}

}  // namespace

void SetFolder(const std::string& dir) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_dir = dir;
}

Slot Describe(int slot) {
    Slot s;
    File f{};
    if (slot < 1 || slot > kSlots || !ReadFile(slot, f)) return s;
    s.used = true;
    s.usable = f.magic == kMagic && f.version == kVersion;
    if (!s.usable) return s;
    s.when = f.when;
    s.chapter = f.chapter;
    s.percent = f.percent;
    return s;
}

void Request(bool save, int slot) {
    if (slot < 1 || slot > kSlots) return;
    g_request.store(save ? slot : -slot);
}

bool Pending() { return g_request.load() != 0; }

Result TakeResult(int& slot) {
    int r = g_result.exchange(int(Result::None));
    slot = g_result_slot.load();
    return Result(r);
}

void Frame() {
#if !defined(__SWITCH__)
    // the tests: a file "state_save" or "state_load" in the folder asks for slot 1
    for (int k = 0; k < 2; k++) {
        const char* name = k ? "state_load" : "state_save";
        if (FILE* t = std::fopen(name, "rb")) {
            std::fclose(t);
            std::remove(name);
            Request(k == 0, 1);
        }
    }
    static int watch = 0;
    if (uint32_t hero = Hero(); hero && watch > 0) {
        const float* p = static_cast<const float*>(kernel::HostPtr(kernel::R32(hero + kPo)));
        if (--watch % 10 == 0) LOGI("states: Spider-Man at %.2f %.2f %.2f facing %.3f", p[12], p[13], p[14], Heading(p));
    }
#endif
    int req = g_request.exchange(0);
    if (!req) return;
    if (req > 0) Save(req);
    else Load(-req);
#if !defined(__SWITCH__)
    watch = 120;
#endif
}

}  // namespace sm2::states
