#pragma once
// The game's script variables (gv_number_of_jumps, gv_num_current_story, ...): floats in two sorted tables of
// {name, value address} pairs, the global one at [0x004FE5B8] and another at [0x004FE5BC], which the game's own
// lookup (0x00296510, through 0x00295FC0) searches by name. Its statistics screen shows many of them. Read here from
// the game's thread, or any thread while the game runs (a value read mid-change is off for a frame, no more).
#include <cstdint>
#include <string>
#include <vector>

namespace sm2::gv {

// the variable's value; false while the game has no variable of that name (before its scripts loaded)
bool Get(const char* name, float& value);
// every variable, name and value (test builds' listings)
std::vector<std::pair<std::string, float>> All();

}  // namespace sm2::gv
