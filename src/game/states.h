#pragma once
// Save states (the debug menu's): five slots beside the game's own saves, as the Wind Waker HD port's portable states
// are, "save where you stand, come back to that spot in seconds". A slot keeps where Spider-Man is (his position and
// facing), the camera, and the story's place (the chapter and the game's progress counters, to recognise it), with
// the time it was made; loading puts him back there. The game's progress itself stays the game's own: a slot is
// loaded only in the chapter it was made in, and never writes the game's save files (they are not touched). Saving
// and loading happen on the game's thread, at its next frame, only while Spider-Man is in play (not in menus,
// cutscenes or loading).
#include <cstdint>
#include <string>

namespace sm2::states {

constexpr int kSlots = 5;

struct Slot {
    bool used = false;
    int64_t when = 0;      // made at (seconds since 1970, the console's time)
    int chapter = 0;       // the story's chapter it was made in (the game's gv_num_current_story)
    float percent = 0;     // the game's completion then
    bool usable = true;    // made by this game and this version of the state format
};

// where the slots' files go (a folder of their own, beside the .nro: never the game's saves)
void SetFolder(const std::string& dir);
// slot 1 to kSlots, read from its file
Slot Describe(int slot);

enum class Result {
    None,
    Saved,
    Loaded,
    Empty,         // nothing in that slot
    NotInPlay,     // in a menu, a cutscene, loading: try again in play
    OtherChapter,  // made in another chapter of the story
    Incompatible,  // another game or another version's format
    Failed,        // the SD card could not take it
};
// from the menu (any thread): done at the game's next frame
void Request(bool save, int slot);
bool Pending();
// the last request's result, once (None while there is none)
Result TakeResult(int& slot);

// the game's thread, from its render once a frame (both modes): carries out a request
void Frame();

}  // namespace sm2::states
