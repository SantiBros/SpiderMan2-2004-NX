#pragma once
// The OpenGL the renderer calls (gl/gl_api.h), on deko3d: the Switch's own graphics API, which talks to the GPU
// without Mesa's driver in between. The renderer (gl/gl_backend.cpp) stays as it is and gets its functions from
// here instead of EGL: textures, buffers, framebuffers, programs and the draw state are kept as GL has them, and
// turned into deko3d's images, memory, command lists and state at each draw. The programs' GLSL is compiled on the
// console by UAM (libuam), deko3d's shader compiler, and kept between runs. Switch only.
#include <cstdint>
#include <string>

namespace dkgl {

// the device, its queue, the window's swapchain (1280x720) and everything the GL calls need; false and why when
// deko3d can't start. The GL context is then "current" for whichever thread calls it (one at a time).
bool Init(std::string& why);
// the GL functions by name, for glapi::Load; null for what is not there
void* GetProcAddress(const char* name);
// the window's framebuffer (0) onto the screen, at the swap interval
void SwapBuffers();
void SwapInterval(uint32_t blanks);
// where the compiled programs are kept between runs (a file beside the .nro); before the first program
void SetShaderCache(const std::string& path);
// the GPU reported an error: the queue stopped (the frames that follow show nothing)
bool Failed();
void Shutdown();

}  // namespace dkgl
