#pragma once
// The port's own menus in six languages: the debug menu (switch/menu.cpp) and the pre-launch menu
// (switch/launcher.cpp) in English, Spanish, French, German, Italian and Portuguese. The text is written in English
// in the code and looked up in a table of the other five (switch/port_text_table.inc). The Menu language setting
// chooses one; Auto follows the game's Language setting when it names one, else the console's language (Portuguese
// too, which the game itself doesn't have). A change shows at once: the menus ask for their text as they draw.
#include <cstdint>
#include <string>

namespace sw::text {

enum Lang : int { kEn, kEs, kFr, kDe, kIt, kPt, kLangs };

// the console's language as the Xbox's codes have it (1 English, 3 German, 4 French, 5 Spanish, 6 Italian,
// 7 Portuguese; 0 another one, English then)
void SetConsole(uint32_t code);
uint32_t Console();
// the menus' language now (from the settings)
Lang Current();
// what Auto gives: the game's Language setting when it names one, else the console's language
Lang Auto();
// an Xbox language code (the settings' and the game's) as a language, and back
Lang FromCode(uint32_t code);
uint32_t CodeOf(Lang lang);
// the language's name in itself ("Français"), UTF-8
const char* NativeName(Lang lang);

// the text (UTF-8) in the current language; the English itself when the table has no line for it
const char* Tr(const char* en);
// the same in a given language (the tests)
const char* TrIn(const char* en, Lang lang);
// printf with the translated format
std::string Format(const char* en_fmt, ...);
// a message put together in English from the table's lines with %s in them (the update's, the save states'): its
// parts found and each translated in turn; else as it is
std::string Message(const std::string& en);
// how many of the table's lines lack a language (the tests): every line must have all five
int Missing(std::string* first = nullptr);

}  // namespace sw::text
