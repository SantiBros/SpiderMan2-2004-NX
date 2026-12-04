// the host side without a window: settings at their defaults, the run folder as the exe folder
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <thread>

#include "app/app.h"

namespace app {

Settings& Get() {
    static Settings s;
    return s;
}
void Load() {}
void Save() {}
void ApplyDisplay() {}
Mode Desktop() { return {1280, 720}; }
Mode Output() { return Desktop(); }
float RenderScale(uint32_t) { return 1.0f; }
// XBE_WIDESCREEN=1: the game's 16:9 picture (src/game/widescreen.cpp), as the GL harness shows it; 2 its close view.
// XBE_LETTERBOX=1 or 2 the same letterboxed in the 4:3 picture
int WideEnv() {
    static const int v = [] {
        const char* e = std::getenv("XBE_WIDESCREEN");
        const char* l = std::getenv("XBE_LETTERBOX");
        int w = e ? std::atoi(e) : 0;
        return w ? w : l ? std::atoi(l) : 0;
    }();
    return v;
}
bool Widescreen() { return WideEnv() != 0; }
bool WideClose() { return WideEnv() == 2; }

std::filesystem::path ExeDir() {
    static const std::filesystem::path dir = std::filesystem::current_path();
    return dir;
}
int Instance() {
    static const int n = [] {
        const char* e = std::getenv("INSTANCE");
        return e ? std::atoi(e) : 0;
    }();
    return n;
}
void* Window() { return nullptr; }

bool OpenSplash() { return false; }
void SplashFirstFrame() {}
void CloseSplash() {}
void OpenGameWindow(bool) {}
bool StartHandover() { return false; }
bool HandingOver() { return false; }
void FinishHandover() {}

std::recursive_mutex& UiLock() {
    static std::recursive_mutex m;
    return m;
}

void Pace() {}

}  // namespace app
