#!/usr/bin/env python3
"""The 4:3 picture's decorated sides, drawn by the renderer's own shader (gl/gl_backend.cpp, kSidesFragment) on a
headless EGL context, shrunk to the pre-launch menu's preview (switch/launcher.cpp) and written as
switch/side_previews.inc: each decoration's left and right side, RGB565, LZ4 blocks (kernel::Lz4Decode).

    python3 tools/art/side_previews.py            (needs a C++ compiler, EGL and Mesa; python3-lz4)
"""
import os, re, struct, subprocess, sys, tempfile
import lz4.block

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# the preview's screen: 1280x720 shrunk to this
W, H = 336, 189
SIDE = 42  # 160 of 1280 at that size
MODES = [(2, 'Web'), (3, 'Suit'), (4, 'Tv'), (5, 'Tv2000'), (6, 'Comic'), (7, 'Skyline'), (8, 'Newspaper'), (9, 'Interface')]

def shader():
    src = open(os.path.join(ROOT, 'gl', 'gl_backend.cpp')).read()
    m = re.search(r'const char\* kSidesFragment = R"\((.*?)\)";', src, re.S)
    return m.group(1)

PROG = r'''
#include <EGL/egl.h>
#include <EGL/eglext.h>
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
static const char* kVs = "#version 430 core\nout vec2 uv;\nvoid main() {\n vec2 t = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n uv = t;\n gl_Position = vec4(t * 2.0 - 1.0, 0.0, 1.0);\n}\n";
static GLuint Compile(GLenum kind, const char* s) {
    GLuint sh = glCreateShader(kind);
    glShaderSource(sh, 1, &s, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(sh, sizeof log, nullptr, log); std::fprintf(stderr, "%s\n", log); std::exit(1); }
    return sh;
}
int main(int argc, char** argv) {
    // argv: fragment file, width, height, out file, modes...
    FILE* f = std::fopen(argv[1], "rb");
    std::vector<char> fs(1 << 20);
    fs.resize(std::fread(fs.data(), 1, fs.size(), f));
    fs.push_back(0);
    int w = std::atoi(argv[2]), h = std::atoi(argv[3]);
    auto getDisplay = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = getDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    eglInitialize(d, nullptr, nullptr);
    eglBindAPI(EGL_OPENGL_API);
    EGLint ca[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE};
    EGLConfig cfg; EGLint n = 0;
    eglChooseConfig(d, ca, &cfg, 1, &n);
    EGLint ctxa[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
    EGLContext c = eglCreateContext(d, n ? cfg : nullptr, EGL_NO_CONTEXT, ctxa);
    if (!eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) { std::fprintf(stderr, "no context\n"); return 1; }
    GLuint p = glCreateProgram();
    glAttachShader(p, Compile(GL_VERTEX_SHADER, kVs));
    glAttachShader(p, Compile(GL_FRAGMENT_SHADER, fs.data()));
    glLinkProgram(p);
    GLuint tex, fbo, vao;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    // a small picture and a ramp bound, as the renderer has them (the static decorations read neither)
    GLuint dummy; glGenTextures(1, &dummy); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dummy);
    unsigned grey[16]; for (unsigned& g : grey) g = 0xFF404040u;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, dummy);
    glUseProgram(p);
    glViewport(0, 0, w, h);
    FILE* out = std::fopen(argv[4], "wb");
    std::vector<unsigned char> px(size_t(w) * h * 4);
    for (int i = 5; i < argc; i++) {
        float mode = float(std::atof(argv[i]));
        glUniform4f(glGetUniformLocation(p, "opts"), mode, 0.0f, (float(w) / float(h)) / (4.0f / 3.0f), 0.0f);
        glUniform4f(glGetUniformLocation(p, "screen"), float(w), float(h), 0.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        // rows top first
        for (int y = h - 1; y >= 0; y--) std::fwrite(px.data() + size_t(y) * w * 4, 1, size_t(w) * 4, out);
    }
    std::fclose(out);
    return 0;
}
'''

def main():
    tmp = tempfile.mkdtemp()
    frag = os.path.join(tmp, 'sides.frag')
    open(frag, 'w').write(shader())
    src = os.path.join(tmp, 'render.cpp')
    open(src, 'w').write(PROG)
    exe = os.path.join(tmp, 'render')
    subprocess.check_call(['g++', '-O2', src, '-o', exe, '-lEGL', '-lGL'])
    # drawn at 4x the preview's size (1344x756) and box-filtered down, for its fine lines
    S = 4
    raw = os.path.join(tmp, 'out.rgba')
    subprocess.check_call([exe, frag, str(W * S), str(H * S), raw] + [str(m) for m, _ in MODES])
    data = open(raw, 'rb').read()
    frame = W * S * H * S * 4
    out = ['// The 4:3 picture\'s decorated sides for the pre-launch menu\'s preview, drawn by tools/art/side_previews.py with',
           '// the renderer\'s own shader (gl/gl_backend.cpp kSidesFragment): each a left and a right side, %dx%d, RGB565,' % (SIDE, H),
           '// LZ4 blocks. Generated: do not edit.',
           'constexpr int kSidePreviewW = %d, kSidePreviewH = %d;' % (SIDE, H)]
    entries = []
    total = 0
    previews = {}
    for k, (mode, name) in enumerate(MODES):
        img = data[k * frame:(k + 1) * frame]
        sides = []
        for side in (0, 1):
            x0 = 0 if side == 0 else W - SIDE
            buf = bytearray()
            for y in range(H):
                for x in range(x0, x0 + SIDE):
                    r = g = b = 0
                    for j in range(S):
                        row = ((y * S + j) * W * S + x * S) * 4
                        for i in range(S):
                            o = row + i * 4
                            r += img[o]; g += img[o + 1]; b += img[o + 2]
                    n = S * S
                    r, g, b = r / n, g / n, b / n
                    v = (int(r * 31 / 255 + 0.5) << 11) | (int(g * 63 / 255 + 0.5) << 5) | int(b * 31 / 255 + 0.5)
                    buf += struct.pack('<H', v)
            comp = lz4.block.compress(bytes(buf), store_size=False, mode='high_compression')
            total += len(comp)
            sides.append((len(buf), comp))
            previews[(name, side)] = bytes(buf)
        for side, (raw_len, comp) in enumerate(sides):
            ident = 'kSide%s%s' % (name, 'Left' if side == 0 else 'Right')
            out.append('const uint8_t %s[] = {' % ident)
            for i in range(0, len(comp), 24):
                out.append('    ' + ', '.join('%d' % b for b in comp[i:i + 24]) + ',')
            out.append('};')
        entries.append((mode, name, sides))
    out.append('struct SidePreview {')
    out.append('    int mode;  // as kSidesFragment\'s opts.x')
    out.append('    const uint8_t* left; uint32_t left_size;')
    out.append('    const uint8_t* right; uint32_t right_size;')
    out.append('};')
    out.append('const SidePreview kSidePreviews[] = {')
    for mode, name, sides in entries:
        out.append('    {%d, kSide%sLeft, %d, kSide%sRight, %d},' % (mode, name, len(sides[0][1]), name, len(sides[1][1])))
    out.append('};')
    path = os.path.join(ROOT, 'switch', 'side_previews.inc')
    open(path, 'w').write('\n'.join(out) + '\n')
    print('wrote %s: %d bytes compressed' % (path, total))
    # a sheet to look at
    if len(sys.argv) > 1:
        from PIL import Image
        sheet = Image.new('RGB', ((SIDE * 2 + 8) * len(MODES), H))
        for k, (mode, name) in enumerate(MODES):
            for side in (0, 1):
                buf = previews[(name, side)]
                im = Image.new('RGB', (SIDE, H))
                pxs = []
                for i in range(0, len(buf), 2):
                    v = buf[i] | buf[i + 1] << 8
                    pxs.append(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
                im.putdata(pxs)
                sheet.paste(im, (k * (SIDE * 2 + 8) + side * SIDE, 0))
        sheet.save(sys.argv[1])

main()
