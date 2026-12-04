#include "switch/port_text.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "switch/settings.h"

namespace sw::text {

namespace {

struct Line {
    const char* en;
    const char* tr[kLangs - 1];  // Spanish, French, German, Italian, Portuguese
};

const Line kTable[] = {
#include "switch/port_text_table.inc"
};

std::atomic<uint32_t> g_console{1};

const std::unordered_map<std::string_view, const Line*>& Index() {
    static const std::unordered_map<std::string_view, const Line*> index = [] {
        std::unordered_map<std::string_view, const Line*> m;
        m.reserve(sizeof kTable / sizeof kTable[0]);
        for (const Line& l : kTable) m.emplace(l.en, &l);
        return m;
    }();
    return index;
}

}  // namespace

void SetConsole(uint32_t code) { g_console.store(code ? code : 1, std::memory_order_relaxed); }
uint32_t Console() { return g_console.load(std::memory_order_relaxed); }

Lang FromCode(uint32_t code) {
    switch (code) {
        case 3: return kDe;
        case 4: return kFr;
        case 5: return kEs;
        case 6: return kIt;
        case 7: return kPt;
        default: return kEn;
    }
}

uint32_t CodeOf(Lang lang) {
    static const uint32_t kCodes[kLangs] = {1, 5, 4, 3, 6, 7};
    return kCodes[lang];
}

const char* NativeName(Lang lang) {
    static const char* kNames[kLangs] = {"English", "Español", "Français", "Deutsch", "Italiano", "Português"};
    return kNames[lang];
}

Lang Auto() {
    const Settings& s = CurrentSettings();
    return s.language ? FromCode(s.language) : FromCode(Console());
}

Lang Current() {
    const Settings& s = CurrentSettings();
    return s.menu_language ? FromCode(s.menu_language) : Auto();
}

const char* TrIn(const char* en, Lang lang) {
    if (lang == kEn || !en || !*en) return en;
    auto it = Index().find(en);
    if (it == Index().end()) return en;
    const char* t = it->second->tr[lang - 1];
    return t && *t ? t : en;
}

const char* Tr(const char* en) { return TrIn(en, Current()); }

std::string Format(const char* en_fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, en_fmt);
    std::vsnprintf(buf, sizeof buf, Tr(en_fmt), ap);
    va_end(ap);
    return buf;
}

namespace {
// the en text as the template t (literal parts between %s, %d, %u or %.1f) fills it: the fills, else false
bool Match(const std::string& t, const std::string& en, std::vector<std::string>& fills, std::vector<std::string>& specs) {
    std::vector<std::string> lits;
    specs.clear();
    std::string cur;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 1 < t.size()) {
            size_t j = i + 1;
            while (j < t.size() && (t[j] == '.' || (t[j] >= '0' && t[j] <= '9') || t[j] == 'l')) j++;
            if (j < t.size() && (t[j] == 's' || t[j] == 'd' || t[j] == 'u' || t[j] == 'f')) {
                lits.push_back(cur);
                cur.clear();
                specs.push_back(t.substr(i, j - i + 1));
                i = j;
                continue;
            }
        }
        cur += t[i];
    }
    lits.push_back(cur);
    if (specs.empty()) return false;
    if (en.compare(0, lits[0].size(), lits[0]) || en.size() < lits[0].size() + lits.back().size() ||
        en.compare(en.size() - lits.back().size(), lits.back().size(), lits.back()))
        return false;
    fills.clear();
    size_t at = lits[0].size(), end = en.size() - lits.back().size();
    for (size_t k = 1; k < lits.size(); k++) {
        size_t next = k + 1 == lits.size() ? end : en.find(lits[k], at);
        if (next == std::string::npos || next > end) return false;
        fills.push_back(en.substr(at, next - at));
        at = next + lits[k].size();
    }
    return true;
}
}  // namespace

std::string Message(const std::string& en) {
    if (en.empty() || Current() == kEn) return en;
    auto it = Index().find(en);
    if (it != Index().end()) return Tr(it->second->en);
    std::vector<std::string> fills, specs;
    for (const Line& l : kTable) {
        if (!std::strchr(l.en, '%') || !Match(l.en, en, fills, specs)) continue;
        // the translated template, its fills put in (translated too when they are messages)
        std::string t = Tr(l.en), out;
        size_t k = 0;
        for (size_t i = 0; i < t.size(); i++) {
            if (t[i] == '%' && k < specs.size() && t.compare(i, specs[k].size(), specs[k]) == 0) {
                out += specs[k] == "%s" ? Message(fills[k]) : fills[k];
                i += specs[k].size() - 1;
                k++;
            } else {
                out += t[i];
            }
        }
        return out;
    }
    return en;
}

int Missing(std::string* first) {
    int n = 0;
    for (const Line& l : kTable)
        for (int i = 0; i < kLangs - 1; i++)
            if (!l.tr[i] || !*l.tr[i]) {
                if (first && first->empty()) *first = l.en;
                n++;
            }
    return n;
}

}  // namespace sw::text
