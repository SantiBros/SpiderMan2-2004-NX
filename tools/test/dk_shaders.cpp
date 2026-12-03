// dk_shaders: every program of a shader list (cache/shaders.cache, the GL renderer's list of the programs it built),
// and the renderer's own full screen passes, made fit for deko3d (gl/dk_glsl.cpp) and compiled with UAM, as the
// Switch's deko3d renderer does on the console. Built on the PC against a host libuam:
//
//   c++ -std=c++20 -O1 -I. -I<libuam>/source tools/test/dk_shaders.cpp gl/dk_glsl.cpp <libuam>/build-host/libuam.a \
//       -o dk_shaders && ./dk_shaders shaders.cache gl/gl_backend.cpp gl/glsl.cpp
//
// Prints each program that does not compile, with UAM's messages (on stderr) and the rewritten text with -v.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "gl/dk_glsl.h"
#include "libuam.h"

namespace {

std::string Read(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// the R"(...)" literals of a source file that are GLSL (start with #version)
std::vector<std::pair<std::string, std::string>> Literals(const std::string& src) {
    std::vector<std::pair<std::string, std::string>> out;
    size_t at = 0;
    while ((at = src.find("R\"(", at)) != std::string::npos) {
        size_t end = src.find(")\"", at + 3);
        if (end == std::string::npos) break;
        std::string text = src.substr(at + 3, end - at - 3);
        // its name: the identifier before " = R\"("
        size_t eq = src.rfind('=', at), nb = src.rfind(' ', eq - 2);
        std::string name = eq != std::string::npos && nb != std::string::npos ? src.substr(nb + 1, eq - nb - 2) : "?";
        if (text.rfind("#version", 0) == 0) out.push_back({name, text});
        at = end + 2;
    }
    return out;
}

bool Compile(DkStage stage, const std::string& glsl, size_t& bytes) {
    uam_compiler* c = uam_create_compiler(stage);
    bool ok = c && uam_compile_dksh(c, glsl.c_str());
    bytes = ok ? uam_get_code_size(c) : 0;
    if (c) uam_free_compiler(c);
    return ok && bytes;
}

}  // namespace

int main(int argc, char** argv) {
    bool verbose = false;
    std::vector<std::pair<std::string, std::pair<std::string, std::string>>> programs;
    std::string full_screen_vs;
    std::vector<std::pair<std::string, std::string>> fragments;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "-v")) {
            verbose = true;
            continue;
        }
        std::string all = Read(argv[i]);
        if (all.rfind("sm2nx glsl list", 0) == 0) {
            size_t at = all.find('\n') + 1;
            int n = 0;
            for (;;) {
                size_t vl = 0, fl = 0;
                int used = 0;
                if (at >= all.size() || std::sscanf(all.c_str() + at, "@program %zu %zu\n%n", &vl, &fl, &used) != 2 || !used) break;
                at += size_t(used);
                programs.push_back({"list #" + std::to_string(n++), {all.substr(at, vl), all.substr(at + vl, fl)}});
                at += vl + fl;
            }
            continue;
        }
        for (auto& [name, text] : Literals(all)) {
            if (name == "kFullScreenVertex") full_screen_vs = text;
            else if (text.find("gl_Position") == std::string::npos) fragments.push_back({name, text});
        }
    }
    for (auto& [name, fs] : fragments) programs.push_back({name, {full_screen_vs, fs}});
    int bad = 0;
    size_t total = 0;
    for (auto& [name, src] : programs) {
        dkglsl::Program p = dkglsl::Rewrite(src.first, src.second);
        size_t vb = 0, fb = 0;
        bool ok = p.error.empty();
        if (!ok) std::fprintf(stderr, "%s: %s\n", name.c_str(), p.error.c_str());
        bool vok = ok && Compile(DkStage_Vertex, p.vs, vb);
        bool fok = ok && Compile(DkStage_Fragment, p.fs, fb);
        if (!vok || !fok) {
            bad++;
            std::printf("FAILED %s (%s)\n", name.c_str(), !vok ? "vertex" : "fragment");
            if (verbose) std::printf("---- vertex\n%s\n---- fragment\n%s\n", p.vs.c_str(), p.fs.c_str());
        }
        total += vb + fb;
        if (verbose && vok && fok)
            std::printf("ok %s: %zu + %zu bytes, %zu loose uniforms, %zu samplers%s\n", name.c_str(), vb, fb, p.loose.size(), p.samplers.size(),
                        p.vs_samplers ? " (vertex too)" : "");
    }
    std::printf("%zu programs, %d failed, %zu KB of DKSH\n", programs.size(), bad, total >> 10);
    return bad ? 1 : 0;
}
