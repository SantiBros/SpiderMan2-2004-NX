// The pre-launch menu on the Switch: its buttons and touch screen, and its picture on the screen (switch/launcher.h).
#include <switch.h>

#include "core/log.h"
#include "switch/launcher.h"
#include "switch/screen.h"
#include "switch/settings.h"

namespace sw::launcher {

namespace {

uint64_t NowMs() { return armTicksToNs(armGetSystemTick()) / 1000000; }

// a direction held: once, then again and again
struct Repeat {
    bool held = false;
    uint64_t next = 0;
    bool Fire(bool down, uint64_t now) {
        if (!down) return held = false;
        if (!held) {
            held = true;
            next = now + 350;
            return true;
        }
        if (now >= next) {
            next = now + 110;
            return true;
        }
        return false;
    }
};

}  // namespace

bool Run(Menu& menu) {
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    Repeat rep[4];
    bool touching = false, plus_alone = false, prepared = false;
    int tx = 0, ty = 0;
    Canvas canvas;
    // the buttons held as the port started (ZL, R...) are not the menu's
    padUpdate(&pad);
    uint64_t ignore = padGetButtons(&pad);
    while (appletMainLoop()) {
        if (QuitRequested()) return false;
        padUpdate(&pad);
        const uint64_t held = padGetButtons(&pad);
        ignore &= held;
        const uint64_t down = padGetButtonsDown(&pad) & ~ignore;
        const uint64_t now = NowMs();
        // the game's A, B and Y as the Buttons setting puts them
        const bool letters = CurrentSettings().buttons == Buttons::Switch;
        const uint64_t confirm = letters ? HidNpadButton_A : HidNpadButton_B;
        const uint64_t back = letters ? HidNpadButton_B : HidNpadButton_A;
        const uint64_t settings = letters ? HidNpadButton_Y : HidNpadButton_X;
        uint32_t keys = 0;
        if (down & confirm) keys |= kConfirm;
        if (down & back) keys |= kBack;
        if (down & settings) keys |= kSettings;
        if (down & (HidNpadButton_L | HidNpadButton_ZL)) keys |= kPrevTab;
        if (down & (HidNpadButton_R | HidNpadButton_ZR)) keys |= kNextTab;
        // + starts the game when let go, unless - came with it (+ and - held is quitting)
        if (down & HidNpadButton_Plus) plus_alone = !(held & HidNpadButton_Minus);
        if (held & HidNpadButton_Minus) plus_alone = false;
        if (plus_alone && !(held & HidNpadButton_Plus)) {
            plus_alone = false;
            keys |= kStart;
        }
        const uint64_t dirs[4] = {HidNpadButton_AnyUp, HidNpadButton_AnyDown, HidNpadButton_AnyLeft, HidNpadButton_AnyRight};
        const uint32_t dir_keys[4] = {kUp, kDown, kLeft, kRight};
        for (int i = 0; i < 4; i++)
            if (rep[i].Fire((held & ~ignore & dirs[i]) != 0, now)) keys |= dir_keys[i];
        if (keys) menu.Input(keys);

        HidTouchScreenState touch = {};
        if (hidGetTouchScreenStates(&touch, 1) && touch.count > 0) {
            touching = true;
            tx = int(touch.touches[0].x);
            ty = int(touch.touches[0].y);
        } else if (touching) {
            touching = false;
            menu.Tap(tx, ty);
        }

        if (menu.Done()) return true;
        if (menu.Dirty()) {
            const uint64_t t0 = NowMs();
            menu.Draw(canvas);
            Picture(canvas);
            if (!prepared) {
                LOGI("launcher: its first page drawn in %llu ms (%ux%u)", (unsigned long long)(NowMs() - t0), canvas.w, canvas.h);
                logx::Sync();
            }
        }
        Pump();
        if (!prepared) {
            // the first page is on screen: the settings' background now, while the player reads it
            prepared = true;
            LOGI("launcher: on screen");
            logx::Sync();
            const uint64_t t0 = NowMs();
            menu.Prepare();
            LOGI("launcher: the pages' backgrounds made in %llu ms", (unsigned long long)(NowMs() - t0));
            logx::Sync();
        }
        svcSleepThread(16'000'000);
    }
    return false;
}

}  // namespace sw::launcher
