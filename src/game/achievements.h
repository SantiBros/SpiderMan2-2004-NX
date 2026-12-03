#pragma once
// Achievements: the game's own 40 awards (its pause menu's Awards, each unlocked the moment the game gives it) and
// the port's own, from the game's statistics (its Stats screen: counts and records) and from photo mode. Read from the
// game's memory once a second; kept in a file of their own, with the time each was unlocked, for every save on the
// console: an award the game gives again on another save is unlocked already.
#include <cstdint>
#include <string>
#include <vector>

namespace sm2::achievements {

struct Info {
    const char* id;          // the key in the file
    const char* name[2];     // English, Spanish (the game's own names for its awards), UTF-8
    const char* desc[2];
    uint32_t goal = 0;       // a count to reach (shown as progress), 0 for a yes or no
    bool game_award = false; // one of the game's awards
    const char* flag = nullptr;   // a game award's script variable, non-zero once the game gave it
    const char* count = nullptr;  // the script variable counted towards goal (a port achievement unlocks at goal)
};

struct Entry {
    const Info* info;
    bool unlocked = false;
    int64_t when = 0;        // seconds since 1970, when it was unlocked
    uint32_t progress = 0;   // towards goal, as last read
};

// for the notifications: one achievement just unlocked, or (info null) `bulk` unlocked at once, as when a save that
// has the game's awards is loaded
struct Notice {
    const Info* info = nullptr;
    uint32_t bulk = 0;
};

// the file they are kept in (sdmc:/config/SpiderMan2Xbox/achievements.txt on the Switch), read now; without it the
// test builds use achievements.txt in the folder they run in
void Load(const std::string& path);
// once a frame from the game's thread: reads the game's memory once a second, unlocks what it has reached
void Tick();
// photo mode's: opened (filter 0), a filter shown (1 to 6)
void PhotoUsed(int filter);
// the list as it stands, in the game's order of its awards then the port's (any thread; a copy)
std::vector<Entry> List();
uint32_t Unlocked();
uint32_t Total();
// unlocked since the last call, oldest first
std::vector<Notice> TakeNew();
// 0 English, 1 Spanish: the names' language, the game's text's (English for its other languages)
int Language();
// the text in the language
const char* Name(const Info& info);
const char* Desc(const Info& info);

}  // namespace sm2::achievements
