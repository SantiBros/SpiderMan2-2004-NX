#pragma once
// The renderer's GLSL made fit for deko3d's shader compiler (UAM): each stage is compiled on its own there, with no
// linking, so what GL works out when it links a program is written into the text instead (gl/dk_gl.cpp).
// - the varyings get locations: the vertex shader's outputs and the fragment shader's inputs by name, so they meet
//   whatever their order;
// - the uniforms outside a block (the full screen passes' `uniform vec4 opts;`) go into a block of their own at
//   binding kLooseBinding, the same in both stages, std140, which glUniform* writes;
// - the version goes to 4.50 (locations on interface blocks).
// Plain C++ with no deko3d in it, so the PC test build can check every program the game makes.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace dkglsl {

constexpr int kLooseBinding = 13;

struct Loose {
    std::string name;
    uint32_t offset = 0, size = 0;  // in the block, bytes
    int comps = 4;                  // floats or ints it holds (a mat4: 16)
    bool integer = false;
};

struct Program {
    std::string vs, fs;               // the text to compile
    std::vector<Loose> loose;         // the block at kLooseBinding, if any
    uint32_t loose_size = 0;          // its size, a multiple of 16
    std::map<int, uint32_t> samplers;  // binding -> GL target (GL_TEXTURE_2D, _CUBE_MAP, _3D), both stages
    std::map<int, bool> shadow;        // binding -> a shadow sampler
    uint32_t ubos = 0;                 // bindings of uniform blocks, a bit each
    bool vs_samplers = false;          // the vertex stage samples textures
    std::string error;                 // empty when it went well
};

Program Rewrite(const std::string& vs, const std::string& fs);

}  // namespace dkglsl
