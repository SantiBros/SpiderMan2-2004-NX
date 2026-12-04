#pragma once
// The pre-launch menu, at every start before the game boots. Drawn with the game's own art, read from the player's
// copy (switch/game_art): the front end's picture, frame and fonts for the first page, the pause menu's for the
// settings. On it the player starts the game in Original Mode (as it was released on the Xbox) or Remaster Mode (with
// the port's additions), and chooses the copy of the game to play (a folder or a disc image), the graphics API, the
// Switch's clocks and the rest of the port's settings, the same ones the debug menu has (settings.ini, saved as they
// change); the achievements are there to look at. Without the art (a copy it can't be read from) the same menu is
// drawn with the console's font.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "switch/game_art.h"
#include "switch/screen.h"
#include "switch/settings.h"

namespace sw::launcher {

// a copy of the game found on the SD card
struct Copy {
    std::string name;   // its file or folder
    std::string kind;   // folder, ISO, CCI in 2 parts...
    std::string about;  // where it's from, its languages
    bool usable = true; // the release the port is made from (or one it can play)
};

// what the menu reads, the layout's own buttons (the Buttons setting decides which of the Switch's is which)
enum Key : uint32_t {
    kUp = 1, kDown = 2, kLeft = 4, kRight = 8,
    kConfirm = 16,   // the game's A
    kBack = 32,      // the game's B
    kSettings = 64,  // the game's Y: the settings from the first page
    kStart = 128,    // +
    kPrevTab = 256,  // L or ZL
    kNextTab = 512,  // R or ZR
};

class Menu {
public:
    // art may be null or not ready: the console's font then; version as the port's ("0.5.0")
    Menu(const art::Art* art, std::vector<Copy> copies, std::vector<std::string> skipped, std::string version);
    ~Menu();

    // the keys newly pressed (with their repeats while held)
    void Input(uint32_t down);
    // a touch let go at x, y on the 1280x720 screen
    void Tap(int x, int y);
    // something changed since the last Draw
    bool Dirty() const;
    // the whole screen, 1280x720
    void Draw(Canvas& out);
    // the pages' backgrounds drawn ahead (the first page is drawn with its own), so the settings open at once
    void Prepare();
    // the first page as the game loads, with the mode chosen; an empty canvas without the game's art
    void DrawLoading(Canvas& out);

    // the player started the game
    bool Done() const;
    GameMode Mode() const;
    size_t CopyIndex() const;
    // the graphics API the settings want changed in the menu (the screen is drawn again with it)
    bool RendererChanged() const;

    // for the previews and tests: the page and tab to show
    void Show(int page, int tab, int row);

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// the language of the menu's text: 1 Spanish (when the game's text will be), else 0 English. From the Language
// setting, or the console's for Auto (the game's code: 5 Spanish)
void SetConsoleLanguage(uint32_t code);

// Switch: the menu on screen until the player starts the game; false when they quit instead (+ and - held, HOME)
bool Run(Menu& menu);

}  // namespace sw::launcher
