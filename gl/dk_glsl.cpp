#include "gl/dk_glsl.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace dkglsl {

namespace {

constexpr uint32_t kTexture2D = 0x0DE1, kTextureCube = 0x8513, kTexture3D = 0x806F;

// a line split into words and single characters, comments left out
std::vector<std::string> Tokens(const std::string& line) {
    std::vector<std::string> t;
    size_t i = 0, n = line.size();
    while (i < n) {
        char c = line[i];
        if (c == '/' && i + 1 < n && line[i + 1] == '/') break;
        if (std::isspace(uint8_t(c))) {
            i++;
            continue;
        }
        if (std::isalnum(uint8_t(c)) || c == '_' || c == '.') {
            size_t j = i;
            while (j < n && (std::isalnum(uint8_t(line[j])) || line[j] == '_' || line[j] == '.')) j++;
            t.push_back(line.substr(i, j - i));
            i = j;
            continue;
        }
        t.push_back(std::string(1, c));
        i++;
    }
    return t;
}

bool IsQualifier(const std::string& w) {
    return w == "flat" || w == "noperspective" || w == "smooth" || w == "centroid" || w == "invariant" || w == "precise" ||
           w == "highp" || w == "mediump" || w == "lowp";
}

uint32_t TypeSlots(const std::string& type) {
    if (type == "mat2" || type == "dmat2") return 2;
    if (type == "mat3" || type == "dmat3") return 3;
    if (type == "mat4" || type == "dmat4") return 4;
    return 1;
}

struct LooseType {
    const char* name;
    uint32_t align, size;
    int comps;
    bool integer;
};
const LooseType kLooseTypes[] = {
    {"float", 4, 4, 1, false},  {"int", 4, 4, 1, true},    {"uint", 4, 4, 1, true},   {"bool", 4, 4, 1, true},
    {"vec2", 8, 8, 2, false},   {"vec3", 16, 12, 3, false}, {"vec4", 16, 16, 4, false}, {"ivec2", 8, 8, 2, true},
    {"ivec3", 16, 12, 3, true}, {"ivec4", 16, 16, 4, true},  {"uvec4", 16, 16, 4, true}, {"mat3", 16, 48, 12, false},
    {"mat4", 16, 64, 16, false},
};
const LooseType* FindLooseType(const std::string& t) {
    for (const LooseType& l : kLooseTypes)
        if (t == l.name) return &l;
    return nullptr;
}

uint32_t SamplerTarget(const std::string& t, bool& shadow) {
    shadow = t.find("Shadow") != std::string::npos;
    if (t.rfind("sampler", 0) != 0 && t.rfind("isampler", 0) != 0 && t.rfind("usampler", 0) != 0) return 0;
    if (t.find("Cube") != std::string::npos) return kTextureCube;
    if (t.find("3D") != std::string::npos) return kTexture3D;
    return kTexture2D;
}

struct Stage {
    std::vector<std::string> lines;
    std::vector<int> depth;  // brace depth at each line's start
};

Stage Split(const std::string& src) {
    Stage s;
    size_t at = 0;
    int depth = 0;
    while (at <= src.size()) {
        size_t eol = src.find('\n', at);
        if (eol == std::string::npos) eol = src.size();
        std::string line = src.substr(at, eol - at);
        s.lines.push_back(line);
        s.depth.push_back(depth);
        for (const std::string& t : Tokens(line)) {
            if (t == "{") depth++;
            if (t == "}") depth--;
        }
        if (eol == src.size()) break;
        at = eol + 1;
    }
    return s;
}

std::string Join(const Stage& s) {
    std::string out;
    for (size_t i = 0; i < s.lines.size(); i++) {
        out += s.lines[i];
        if (i + 1 < s.lines.size()) out += '\n';
    }
    return out;
}

// a varying: where its declaration starts and how many locations it takes
struct Varying {
    size_t line = 0;
    std::string name;
    uint32_t slots = 1;
};

// the stage's varyings of direction `dir` ("out" in the vertex shader, "in" in the fragment one) without a layout
std::vector<Varying> FindVaryings(const Stage& s, const char* dir) {
    std::vector<Varying> out;
    for (size_t i = 0; i < s.lines.size(); i++) {
        if (s.depth[i] != 0) continue;
        std::vector<std::string> t = Tokens(s.lines[i]);
        if (t.empty() || t[0] == "layout" || t[0][0] == '#') continue;
        size_t k = 0;
        while (k < t.size() && IsQualifier(t[k])) k++;
        if (k >= t.size() || t[k] != dir) continue;
        k++;
        if (k >= t.size()) continue;
        // a block: `out V {` (the brace here or on the next line)
        bool block = (k + 1 < t.size() && t[k + 1] == "{") || (k + 1 == t.size() && i + 1 < s.lines.size() &&
                                                              !Tokens(s.lines[i + 1]).empty() && Tokens(s.lines[i + 1])[0] == "{");
        if (block) {
            if (t[k].rfind("gl_", 0) == 0) continue;
            Varying v{i, t[k], 0};
            // the members, up to the closing brace
            int depth = 0;
            bool opened = false;
            for (size_t j = i; j < s.lines.size(); j++) {
                std::vector<std::string> m = Tokens(s.lines[j]);
                for (size_t q = 0; q < m.size(); q++) {
                    if (m[q] == "{") depth++, opened = true;
                    if (m[q] == "}") depth--;
                }
                if (j != i && depth >= 1) {
                    // a member line inside: qualifiers, type, name, [array], ;
                    size_t p = 0;
                    while (p < m.size() && IsQualifier(m[p])) p++;
                    if (p + 1 < m.size() && m[p] != "{" && m[p] != "}") {
                        uint32_t n = TypeSlots(m[p]);
                        if (p + 3 < m.size() && m[p + 2] == "[") n *= uint32_t(std::max(1, std::atoi(m[p + 3].c_str())));
                        v.slots += n;
                    }
                }
                if (opened && depth == 0) break;
            }
            if (!v.slots) v.slots = 1;
            out.push_back(v);
            continue;
        }
        // a variable: type name [N] ;
        if (k + 2 > t.size()) continue;
        const std::string& type = t[k];
        const std::string& name = t[k + 1];
        if (name.rfind("gl_", 0) == 0) continue;
        uint32_t n = TypeSlots(type);
        if (k + 4 < t.size() && t[k + 2] == "[") n *= uint32_t(std::max(1, std::atoi(t[k + 3].c_str())));
        out.push_back({i, name, n});
    }
    return out;
}

// uniforms outside a block, samplers and uniform blocks
void FindUniforms(Stage& s, bool vertex, Program& p, std::vector<std::pair<std::string, const LooseType*>>& loose) {
    for (size_t i = 0; i < s.lines.size(); i++) {
        if (s.depth[i] != 0) continue;
        std::vector<std::string> t = Tokens(s.lines[i]);
        if (t.empty()) continue;
        auto has = [&](const char* w) { return std::find(t.begin(), t.end(), w) != t.end(); };
        if (!has("uniform")) continue;
        int binding = -1;
        for (size_t k = 0; k + 2 < t.size(); k++)
            if (t[k] == "binding" && t[k + 1] == "=") binding = std::atoi(t[k + 2].c_str());
        size_t u = size_t(std::find(t.begin(), t.end(), "uniform") - t.begin());
        if (u + 1 >= t.size()) continue;
        const std::string& type = t[u + 1];
        bool shadow = false;
        if (uint32_t target = SamplerTarget(type, shadow)) {
            if (binding < 0) {
                p.error = "a sampler without a binding: " + s.lines[i];
                continue;
            }
            p.samplers[binding] = target;
            p.shadow[binding] = shadow;
            if (vertex) p.vs_samplers = true;
            continue;
        }
        if (binding >= 0) {  // a uniform block
            if (binding < 32) p.ubos |= 1u << binding;
            continue;
        }
        if (has("layout")) continue;
        const LooseType* lt = FindLooseType(type);
        if (!lt || u + 2 >= t.size()) {
            if (!lt && u + 2 < t.size() && t[u + 2] == "{") p.error = "a uniform block without a binding: " + s.lines[i];
            continue;
        }
        const std::string& name = t[u + 2];
        bool known = false;
        for (auto& [n, ty] : loose)
            if (n == name) known = true;
        if (!known) loose.push_back({name, lt});
        s.lines[i] = "// (in the loose uniforms' block) " + s.lines[i];
    }
}

// the line after the #version and #extension lines at the top
size_t AfterHeader(const Stage& s) {
    size_t at = 0;
    for (size_t i = 0; i < s.lines.size(); i++) {
        std::vector<std::string> t = Tokens(s.lines[i]);
        if (t.empty()) continue;
        if (t[0] == "#" && t.size() > 1 && (t[1] == "version" || t[1] == "extension")) {
            at = i + 1;
            continue;
        }
        break;
    }
    return at;
}

void Version(Stage& s) {
    for (std::string& l : s.lines) {
        std::vector<std::string> t = Tokens(l);
        if (t.size() >= 3 && t[0] == "#" && t[1] == "version") {
            if (std::atoi(t[2].c_str()) < 450) l = "#version 450 core";
            return;
        }
    }
    s.lines.insert(s.lines.begin(), "#version 450 core");
    s.depth.insert(s.depth.begin(), 0);
}

}  // namespace

Program Rewrite(const std::string& vs_src, const std::string& fs_src) {
    Program p;
    Stage vs = Split(vs_src), fs = Split(fs_src);
    Version(vs);
    Version(fs);

    // the varyings: locations by name, from the vertex shader's order
    std::map<std::string, uint32_t> at;
    uint32_t next = 0;
    std::vector<Varying> outs = FindVaryings(vs, "out"), ins = FindVaryings(fs, "in");
    // a name both have keeps the vertex shader's count, the larger one
    std::map<std::string, uint32_t> slots;
    for (const Varying& v : outs) slots[v.name] = v.slots;
    for (const Varying& v : ins) slots[v.name] = std::max(slots[v.name], v.slots);
    for (const Varying& v : outs)
        if (!at.count(v.name)) at[v.name] = next, next += slots[v.name];
    for (const Varying& v : ins)
        if (!at.count(v.name)) at[v.name] = next, next += slots[v.name];
    char buf[64];
    for (const Varying& v : outs) {
        std::snprintf(buf, sizeof buf, "layout(location = %u) ", at[v.name]);
        vs.lines[v.line] = buf + vs.lines[v.line];
    }
    for (const Varying& v : ins) {
        std::snprintf(buf, sizeof buf, "layout(location = %u) ", at[v.name]);
        fs.lines[v.line] = buf + fs.lines[v.line];
    }

    // the loose uniforms: one block, the same in both stages
    std::vector<std::pair<std::string, const LooseType*>> loose;
    FindUniforms(vs, true, p, loose);
    FindUniforms(fs, false, p, loose);
    if (!loose.empty()) {
        std::string block = "layout(std140, binding = " + std::to_string(kLooseBinding) + ") uniform DkglLoose {\n";
        uint32_t off = 0;
        for (auto& [name, lt] : loose) {
            off = (off + lt->align - 1) / lt->align * lt->align;
            p.loose.push_back({name, off, lt->size, lt->comps, lt->integer});
            block += std::string("    ") + lt->name + " " + name + ";\n";
            off += lt->size;
        }
        p.loose_size = (off + 15) / 16 * 16;
        block += "};";
        vs.lines.insert(vs.lines.begin() + long(AfterHeader(vs)), block);
        fs.lines.insert(fs.lines.begin() + long(AfterHeader(fs)), block);
        p.ubos |= 1u << kLooseBinding;
    }
    p.vs = Join(vs);
    p.fs = Join(fs);
    return p;
}

}  // namespace dkglsl
