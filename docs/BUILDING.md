# Building Spider-Man 2 (Xbox) for Switch

[← Back to the README](../README.md)

Players: the [install guide](INSTALL.md#building-the-port) has the step-by-step version of this page
([en español](INSTALL.es.md#compilar-el-port)). This page is for building by hand, the test builds used for
development, the tests, and making a release.

- [The builder](#the-builder)
- [By hand](#by-hand)
- [The PC test build](#the-pc-test-build)
- [The ARM test build](#the-arm-test-build)
- [Tests](#tests)
- [Making a release](#making-a-release)

## The builder

```sh
bash build.sh [--yes] [--copy-game] <your game>      # a disc image, the game's folder, or default.xbe
```

`--copy-game` also copies the game into the SD card folder (every part of a split image, or `default.xbe` and
`data/`); `--yes` installs missing tools without asking. On Windows, [`build-windows.cmd`](../build-windows.cmd) runs
[`tools/windows/build-windows.ps1`](../tools/windows/build-windows.ps1): it installs WSL with Ubuntu if there is none
(`wsl --install -d Ubuntu`, then a restart), asks for the game with a file dialog (or takes the file dropped onto
it), copies the port's files into `~/SpiderMan2-2004-NX-<version>` in Linux (building on `/mnt/c` is much slower),
runs `build.sh --yes` there, and copies `out/sd/switch` to `SD card\switch` beside itself, with the game, which it
copies on the Windows side. `.gitattributes` keeps both files in Windows line endings.

| Step | What it does |
|---|---|
| 1. Tools | Checks git, CMake, Ninja, a C++20 compiler, wget and devkitPro (`$DEVKITPRO`, `/opt/devkitpro` by default, with `switch-dev`, `deko3d`, `switch-mesa` and `dkp-meson-scripts`), and meson, bison, flex and Python's mako while libuam isn't built. Where `apt-get` is, it offers to install what is missing: the packages, devkitPro's `install-devkitpro-pacman` (with the `/etc/mtab` link WSL may lack), then `dkp-pacman -S --needed switch-dev switch-mesa deko3d dkp-meson-scripts`. It builds [libuam](https://github.com/averne/libuam), deko3d's shader compiler, into `$DEVKITPRO/portlibs/switch` the first time ([`tools/switch/build_libuam.sh`](../tools/switch/build_libuam.sh), a fixed commit; `build-libuam.log`). Then it builds the PC tools in `build-tools/` from [`tools/xbe`](../tools/xbe): `xbe_recomp`, `xbe_extract` and `xbe_symbols`. CMake downloads Zydis and toml++ the first time. |
| 2. default.xbe | Takes it from the folder, or copies it out of the disc image with `xbe_extract` (the port's own disc reader), checks its SHA-1 against the supported release, and puts it in `assets/default.xbe`. |
| 3. Recompile | `xbe_recomp config/game.toml --xdk sdk/xdk` writes `generated/game/`: 128 partitions of C++, `x86_func_mapping.cpp` and `image_symbols.h`. |
| 4. The .nro | [`switch/build.sh`](../switch/build.sh) compiles the generated code and the host code (with the GPU renderer in [`gl/`](../gl)) with devkitA64, links deko3d, libuam (as one object whose only global symbols are its `uam_` functions: switch-mesa carries another copy of Mesa's GLSL compiler) and Mesa's OpenGL from `switch-mesa`, and makes `build-switch/SpiderMan2Xbox.nro` (with its `.elf` and `.map`). |
| 5. SD card folder | `out/sd/switch/SpiderMan2Xbox/` with the `.nro`, `README.txt` and `game/` (with the game in it, with `--copy-game`). |

Logs: `build-tools.log`, `build-recomp.log`, `build-switch.log`. Tested with Ubuntu 24.04 (also under WSL 2),
CMake 3.28, Ninja 1.11, GCC 13 and devkitA64 (GCC 16.1) with libnx 4.12, deko3d, switch-mesa 20.1 and libuam
(`f8c9eef`). `JOBS=N` sets the number of compile jobs
(all cores by default).

`assets/`, `generated/`, `build-switch/`, `out/` and `SD card/` hold your copy of the game or code made from it. They are
in `.gitignore`: never commit them, never upload what's in them.

## By hand

```sh
cmake -S tools/xbe -B build-tools -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-tools
cp /path/to/your/default.xbe assets/
build-tools/xbe_recomp config/game.toml --xdk sdk/xdk          # writes generated/game
bash switch/build.sh                                          # writes build-switch/SpiderMan2Xbox.nro
```

`switch/build.sh` rebuilds only what changed: a partition of generated code when its `.cpp` is newer than its
object, host code when its source, any header or `VERSION` is newer. `SKIP_GEN=1` skips the generated code
check, `NO_LINK=1` stops before linking. The version comes from [`VERSION`](../VERSION) and goes into the
`.nro`'s metadata and onto the start screen.

## The PC test build

A Linux build of the same runtime and game code, headless, with the CPU renderer that the Switch build uses
([`sdk/harness`](../sdk/harness/README.md)). It is how the port is tested between console runs:

```sh
bash sdk/harness/build.sh -r . -g generated/game -o out/harness -n sm2
cd out/run && SWITCH=1 PULSE=1 ../harness/sm2 "/path/to/Spider-Man 2.iso"   # or the game's folder
```

| Variable | What it does |
|---|---|
| `SWITCH=1` | The Switch build's pacing: 60 frames a second, a frame drawn when as long as the last drawing has passed (at least half a second), saved as `cap/switch_<frame>.tga` from the first one with draws. |
| `PULSE=1` | The Switch build's status line every 2 seconds: the kernel or library function each game thread is in. |
| `LOGBG=1` | The log kept in memory and written once a second by a thread of its own, as the Switch build writes it. |
| `SCRIPT=pad.txt` | Presses from a script, lines of `frame buttons [frames held]`, for example `1000 START 30`. Buttons: `UP DOWN LEFT RIGHT START BACK A B X Y BLACK WHITE LT RT LTHUMB RTHUMB`, the left stick `LS LSD LSL LSR` (up, down, left, right) and the right stick `RS RSD RSL RSR`, joined with `+`. |
| `cmd`, `capnow` | Playing live: a file `cmd` in the run folder holding `buttons [frames held]` is pressed once and removed; with `GL=1`, an empty file `capnow` saves the next frame as `cap/gl_<frame>.tga` and is removed. |
| `CAP=1` | With `SWITCH=1`, every drawn frame's draws listed in `cap/draws_<frame>.txt`. |
| `REF=N` | Without `SWITCH`, every Nth frame drawn into `cap/ref_<frame>.tga` (the game then runs unpaced). |
| `XBE_LANGUAGE=n` | The console's language as the Xbox's code, as the Switch build sets it from the system language: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian (the game then gets the multi-language `game.ini` and the English voices). |

[`tools/test/switch_screen.py`](../tools/test/switch_screen.py) puts a captured frame on a 1280×720 Switch screen,
as the Switch build shows it. To reach the city: `1000 START 30`, `1400 Y 30`, then `A 30` at 1800, 2200, 2600
and 3000.

### With the GPU renderer

The Switch build draws with the OpenGL renderer in [`gl/`](../gl). The test build can run it too, on a headless
EGL context (Mesa; llvmpipe when there is no GPU), into a 1280×720 screen like the Switch's:

```sh
sudo apt install libegl-dev libgl-dev libegl-mesa0 libgl1-mesa-dri   # EGL, GL headers, Mesa
DEFS="-DXBE_GL_HARNESS" LIBS="-lEGL" bash sdk/harness/build.sh -r . -g generated/game -o out/harness_gl \
    -n sm2 -e gl/gl_api.cpp -e gl/glsl.cpp -e gl/gl_backend.cpp
cd out/run && GL=1 RT=1 ../harness_gl/sm2 "/path/to/your/game"
```

| Variable | What it does |
|---|---|
| `GL=1` | The GPU renderer, every frame, paced as the game asks (a frame every two vertical blanks: 30 a second). Every 5 seconds a `perf:` line says where a frame's time goes, and a `hitch:` line names a frame that took far longer than the others. |
| `RT=1` | The renderer on a thread of its own, as on the Switch. |
| `GLCAP=N`, `GLCAP_AT="f f ..."` | Every Nth frame, or those frames, saved as `cap/gl_<frame>.tga` (the 4:3 picture, or the whole 1280×720 screen for a 16:9 picture or 4:3 with sides). |
| `XBE_RES=720`, `XBE_RES=1080` | The picture drawn that tall, as the debug menu's Resolution sets it on the Switch. |
| `XBE_WIDESCREEN=1` | The game's own 16:9 picture (Screen: 16:9 full screen). |
| `XBE_SIDES=1` to `5` | A 4:3 picture with blurred or spider-web sides, the web in the suit's colours, or a 70s (4) or 2000s (5) CRT TV. |
| `XBE_SHARP=1`, `XBE_ANISO=16` | The sharper upscaling, anisotropic filtering. |
| `XBE_CRT=1`, `2` | The CRT filter, light or strong. |
| `REFAT="f f ..."` | Those frames drawn by the CPU renderer too, as `cap/ref_<frame>.tga`, to compare the two. |
| `GLDUMP=f` | Every colour target as frame `f` leaves them, as `cap/gltarget_*.tga`, and guest memory under each. |
| `GLREC="from to"` | Those frames into `cap/rec.mp4` at 60 frames a second, through `ffmpeg`. |
| `TIMESCALE=0.15` | The game's clock at that fraction of real time (also without `GL`): with `GL=1` every frame then covers a 60th of a second of the game however long it takes to draw, so a recording plays smoothly at the game's speed. |

To find out why a pixel differs between the two renderers (frame numbers: the GPU renderer counts from 0, so its
frame `f - 1` is `REFAT`'s frame `f`; draws count from 1 there and from 0 in the CPU renderer):

| Variable | What it does |
|---|---|
| `GLPROBE="frame x y"` | Every draw of that frame that changes the pixel (x, y), with its colour, depth, stencil, textures and vertex layout. `GLPROBE_ALL=1`: every draw, changed or not. |
| `GLPROBE_RAW=draw` | That draw again without blending, depth, stencil or alpha tests: how many samples it covers and where, its GLSL (`probe_vs.glsl`, `probe_fs.glsl`) and every vertex's position (`probe_pos.txt`). `v<count>` picks the draw by its vertex count, steadier from run to run than its number. |
| `GLTRACECLEAR=frame` | That frame's clears. |
| `GLSQUEEZE=frame` | In the 16:9 picture, that frame's draws and whether each was kept 4:3 or left across the screen, with its box on screen, depth range, first texture and blending. |
| `GLGPUTIME=1` | The GPU's time for each frame in the `perf:` lines, from timer queries. Test builds only: on the Switch it stalls the driver. |
| `FENCETRACE=frame` | From that frame, each fence the game inserts and waits for, with the caller, in the log. |
| `DRAWTRACE=frame` | Every draw of that frame into `drawtrace.txt`: its vertex count and first vertex, and the return addresses into the game's code on the guest stack (which of the game's functions drew it). `DRAWTRACE_VERTS=1`: every vertex's position and texture coordinates too. |
| `PEEK="frame address bytes; ..."` | Guest memory logged at that frame; `*address` reads the address there first. |
| `FILESWAP="a=b"` | A file the game opens whose name holds `a` (any case) is `b` instead: `FILESWAP="activision.xmv=openingmovie.xmv"` plays a cutscene at the start, to see the movies without playing to them. |
| `RUMBLELOG=1`, `RANDLOG=N`, `FMODCHECK=N` | Every change of the rumble the game asks for; the first N values of the C library's `rand()`; the first N results of its x87 `fmod`, against the host's. |
| `TRACE="x,y"`, `PROBES="x,y ..."` | In `REFAT`'s frames: every triangle over the pixel, why it was or wasn't drawn (culled, depth, stencil, alpha test) and the stencil before and after; `PROBES` the colour each draw leaves there. |
| `IDMAP=1` | `cap/ids_<frame>.bin`: for each pixel, the last four CPU renderer draws that wrote it. |
| `DUMPDRAW=n`, `DUMPTEX=address` | That draw, or every draw reading that texture (physical address, hex): its vertices in and out, each vertex program instruction, the constants. |
| `DUMPTRIS=n`, `DUMPTRIS=stencil` | That draw's triangles, or every stencil draw's, as the vertex stage left them, to `dump_tris_<draw>.txt`. |
| `DRAWLIST=1` | In `REFAT`'s frames, a line for every draw: primitive, vertices, target, first texture, blending, alpha and depth tests, fill mode. |
| `GLDUMPTEX=address` | That texture's levels as the GPU renderer decodes them, to `gltex_<address>_<level>.tga` (uncompressed formats). |
| `DRAWSTACK="frames"` | In those frames, every draw with the game's code addresses on its guest stack, into `drawstack.txt`. |

Files in the run folder that a running test build acts on (and removes): `cmd` (a press, `BUTTONS [frames]`), `capnow`
(this frame saved), `dump` (guest memory into `dump_<n>.bin`), `gvars` (every game script variable and its value into
`gvars_<n>.txt`), `liststack` (the next 1,500 quads and strings put on the render list, with their callers, into
`liststack.txt`: who draws what of the HUD), `viewlog` (the next 120 world-to-view matrices set, with their callers,
into `viewlog.txt`). The achievements of a test run are kept in `achievements.txt` in the run folder.

**deko3d's shaders on the PC.** [`tools/test/dk_shaders.cpp`](../tools/test/dk_shaders.cpp), built against a host
build of libuam, makes every program of a shader list (`cache/shaders.cache` from the GL renderer) and the
renderer's own passes fit for deko3d and compiles them as the console does, printing any that fail (the command is
at its top). The deko3d renderer itself only runs on a console.

A recording for clips: `RT=1 GL=1 TIMESCALE=0.15 GLREC="from to"` with a `SCRIPT`, then
[`tools/art/make_clip.sh`](../tools/art/make_clip.sh) for an animated WebP and
[`tools/art/make_reel.sh`](../tools/art/make_reel.sh) for an MP4 under 10 MB. Note that the title screen's attract
demos are the game's own video files (`data/movies/xbox/attract*.xmv`), not the engine drawing: clips meant to show
the port must come from play.

The README's banner, the social preview, the install steps and the 1,000 downloads thank-you come from
[`tools/art/make_art.py`](../tools/art/make_art.py): `python3 tools/art/make_art.py <fonts> <frame.tga> <frame.tga> docs/images`,
with frames from `GLCAP` (the banner uses the title screen, `CROP_TOP=0.17 CROP_BOTTOM=0.15` to leave out its logo
and its prompt) and the Barlow Condensed font, which isn't included. `make_art.py steps <fonts> docs/images` and
`make_art.py thanks <fonts> docs/images` make only the install steps or only the thank-you, without frames. The
banner and the social preview carry a 1,000+ downloads tag (`MILESTONE`).

## The ARM test build

The same test build compiled for the Switch's processor (AArch64) and run under `qemu-aarch64`, with the Switch
build's memory layout. It catches what differs between x86 and ARM in the game's code and the runtime:

```sh
sudo apt install g++-aarch64-linux-gnu qemu-user-static
CXX=aarch64-linux-gnu-g++ ARCH="-march=armv8-a+crc+crypto -mtune=cortex-a57" DEFS="-DXBE_SEGMENTED=1" \
    GEN_OPT=-O2 LDFLAGS=-static bash sdk/harness/build.sh -r . -g generated/game -o out/harness_arm -n sm2
cd out/run_arm && SWITCH=1 PULSE=1 qemu-aarch64-static ../harness_arm/sm2 "/path/to/your/game"
```

It runs about ten times slower than the PC build: the title screen comes after about a minute, the city
after six to ten minutes.

## Tests

[`tools/test`](../tools/test) holds the tests for the disc image reader, run against your own copy:

| Tool | What it does |
|---|---|
| `make_xiso.py <folder> <out.iso> [--whole-disc] [--split BYTES]` | An XISO of the game's folder (checked against `extract-xiso`), optionally as a full disc layout or split into parts |
| `make_cci.py <in.iso> <out.cci> [--split BYTES] [--hc]` | A CCI as Repackinator's XboxToolkit writes it |
| `disc_check.cpp` | Reads every file of the folder back out of an image, whole and in random pieces from four threads, and compares byte for byte |
| `lz4_cases.py` + `lz4_check.cpp` | The LZ4 decoder against blocks compressed at every level, cut blocks included, under AddressSanitizer |

```sh
g++ -std=c++20 -O2 -I sdk/runtime tools/test/disc_check.cpp sdk/runtime/kernel/{disc,image}.cpp -o disc_check
./disc_check /path/to/game-folder "/path/to/Spider-Man 2.cci"
```

CSO files for testing come from [`ciso`](https://github.com/antangelo/ciso) (`cargo build --release`). The
images you make are your copy of the game: keep them out of the repository.

The in-app update's own parts (HTTP through redirects and chunks, the newest release in GitHub's list, unlocking a
locked `.nro` as it downloads) are tested with OpenSSL standing in for the Switch's AES and TLS:

```sh
bash tools/test_update.sh /path/to/default.xbe
```

## Making a release

1. **The version:** raise [`VERSION`](../VERSION), add the version to [`CHANGELOG.md`](../CHANGELOG.md), and
   update both READMEs ([English](../README.md) and [Spanish](../README.es.md): the "New in" box, the status,
   the version in the install steps) and the player's guide [`switch/README-switch.txt`](../switch/README-switch.txt).
2. **Check it:** build with `build.sh` from a clean checkout, run it on the PC test build and, if you can, on a
   console. For the editions built apart (the European French, German and Spanish one), their patch must be in
   `assets/editions/` before the Switch build, which carries it: `python3 tools/edition_patch.py make <its
   default.xbe> <the supported default.xbe> assets/editions/europe-fr-de-es.patch "Europe (French, German, Spanish)"`
   (it also writes the `.locked` copy for the installer page; the edition is listed in
   [`installer/editions.json`](../installer/editions.json)). The PC test build takes them with
   `XBE_EDITIONS=assets/editions`.
3. **The zip:** commit, then `bash tools/make_release.sh` writes `out/SpiderMan2-2004-NX-<version>.zip` (the
   repository at that commit) and prints its SHA-256. It refuses a zip with game files in it.
4. **The locked .nro, the symbols and the installer page:** with the `.nro` of step 2 in `build-switch/`,
   `bash tools/make_installer_site.sh <default.xbe>` locks it with the supported `default.xbe`'s game code (lock
   version 2; versions before 0.4.0, built with `TREE=`, with the whole file, version 1)
   ([`tools/lock_nro.py`](../tools/lock_nro.py)) and writes `out/site/<version>/` (the locked `.nro` and the SD card
   folder's text files), the installer page and `versions.json` (the versions in `out/site/`, newest first, titled
   from [`installer/versions.json`](../installer/versions.json): add the new one there), and `out/release/`:
   `SpiderMan2Xbox-<version>.nro.locked` and `SpiderMan2Xbox-<version>-symbols.elf` (the `.elf`'s names and debug
   information, checked to hold no code or data). Without `out/site/` it starts from the `gh-pages` branch, so the
   page keeps offering every earlier version. `TREE=<an older version's checkout, built with its switch/build.sh>`
   adds that version instead. The site goes on the `gh-pages` branch, alone (an orphan commit, force-pushed), which GitHub Pages serves
   at `https://<owner>.github.io/<repository>/` once Settings → Pages takes its source from that branch. The page
   must be served from the same site as the locked `.nro`: GitHub's release downloads can't be read by a page.
5. **On GitHub:** tag `v<version>` on that commit, and publish a release with the zip, the locked `.nro` and the
   symbols attached, marked as a pre-release while the port is an early test.

The release description, in English and Spanish:

1. A one-line summary.
2. **"Which file do I download?" / "¿Qué archivo descargo?"**: a table. Players use the installer page (it takes
   the locked `.nro` from the site, not from the release). `SpiderMan2Xbox-<version>.nro.locked` is the same
   locked port, for unlocking on a computer with `tools/lock_nro.py`. `SpiderMan2-2004-NX-<version>.zip` holds the
   builder, to make the `.nro` from your own copy instead. `SpiderMan2Xbox-<version>-symbols.elf` is for developers
   reading crash reports, not for playing. "Source code (zip)" and "Source code (tar.gz)" are added by GitHub: the
   same code as the zip, without the version's folder name. The `.nro` itself is never published: it contains the
   game's code.
3. What's new (from the changelog, in players' words), how to install it, updating from the previous version,
   known issues.
4. At the end, the SHA-256 of the zip and of the locked `.nro`.
