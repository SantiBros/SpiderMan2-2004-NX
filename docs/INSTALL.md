# Installing Spider-Man 2 (Xbox) on the Switch

[![English](https://img.shields.io/badge/lang-English-dc1e2e?style=for-the-badge)](INSTALL.md)
[![Español](https://img.shields.io/badge/idioma-Espa%C3%B1ol-1c2233?style=for-the-badge)](INSTALL.es.md)

[← Back to the README](../README.md)

> [!TIP]
> **New to Switch homebrew?** You first need a console that runs custom firmware (Atmosphère) with the
> Homebrew Menu. The community guide [switch.hacks.guide](https://switch.hacks.guide/) explains how, step by
> step. The words used on this page are explained in the [glossary](#glossary).

The port is made with **your own copy** of the game, in one of two ways. The quick one: the
[installer page](#the-installer-page), in the browser of your phone or computer, unlocks the release's locked `.nro`
with your game, in a minute. The other: [build it](#building-the-port) from your game on a Windows or Linux
computer. Either way the result is a `.nro` made with your copy, and it goes on the SD card with your game.

- [Getting your game](#getting-your-game)
  - [With a modded Xbox](#with-a-modded-xbox)
  - [The formats the port reads](#the-formats-the-port-reads)
- [The installer page](#the-installer-page)
- [Building the port](#building-the-port) (instead of the installer page)
  - [On Windows](#on-windows)
  - [On Linux](#on-linux)
  - [Installing the tools by hand](#installing-the-tools-by-hand)
  - [On Windows, by hand](#on-windows-by-hand)
  - [What the builder says](#what-the-builder-says)
- [Copying it to the SD card](#copying-it-to-the-sd-card)
- [The first start](#the-first-start)
- [Saves](#saves)
- [Updating](#updating)
- [Troubleshooting](#troubleshooting)
- [Reporting a bug](#reporting-a-bug)
- [Glossary](#glossary)

## Getting your game

You need *Spider-Man 2* for the **original Xbox**, the release whose `default.xbe` has the SHA-1
`853bcb253c5baea2d7e2d9b59e5888b4c87bb402` (title ID `4156002B`, version 4, the US edition). From 0.4.0 another
edition works too if its game code is the same (`b3d6d36a707840a9dcc047f0302b41edc61dfee2`: the program itself,
without the header that names its region), and from 0.4.1 the European French, German and Spanish one ("Spider-Man 2
(Europe) (Fr,De,Es)", `default.xbe` SHA-1 `ad4f0d360fc5a1869005331fe50f54a711426029`), whose `default.xbe` the
installer page and the port make into the US one with a small patch. They check it, so you don't have to work it out
yourself (the builder, `build.sh`, takes only the US one). The port never downloads anything: it uses the copy you give
it.

### With a modded Xbox

An ordinary PC DVD drive can't read original Xbox game discs. The usual way to copy your own disc is a
modded Xbox:

1. On the Xbox, a tool such as [DVD2Xbox](https://consolemods.org/wiki/Xbox:DVD2Xbox) copies the disc to the
   Xbox's hard disk, either as files ("Copy DVD/CD to Harddisk") or as an ISO ("ISO Ripper", a full disc
   image split into parts).
2. Copy that folder or those files to your computer over the network, with an FTP program such as
   FileZilla (modded Xbox dashboards run an FTP server).

Copying a disc with a PC is only possible with very particular drives; the
[Redump wiki](http://wiki.redump.org/) has the details. Whatever the tool, the result is either the game's
files (`default.xbe` and the `data` folder) or a disc image, and the port takes both.

### The formats the port reads

| What you have | Works? |
|---|---|
| The disc's files: `default.xbe` and the `data` folder | ✅ |
| `.iso` or `.xiso`: a trimmed XISO (as `extract-xiso`, `xdvdfs` or Repackinator make) | ✅ |
| `.iso`: a full disc dump (with the video partition first, as Redump's are) | ✅ |
| `.cci`: compressed, as Repackinator makes for Cerbios | ✅ |
| `.cso`: compressed (version 2, LZ4), as Repackinator, `ciso` or `xdvdfs` make for StellarOS | ✅ |
| Any of the above split into parts: `name.1.iso`, `name.2.iso`, ... (also `.1.cci`, `.1.cso`) | ✅ put all the parts in the folder |
| `.zip`, `.7z`, `.rar` | ❌ extract the image or the folder from them first |
| An Xbox 360 disc image, or a PSP-style CSO (version 1, zlib) | ❌ |

If a tool split your image with another naming, rename the parts to `name.1.iso`, `name.2.iso`, and so on,
in order. On a FAT32 SD card no file can be over 4 GB: a full disc dump must be split, or turned into a
trimmed XISO or a `.cci` / `.cso` (this game fits in about 1.7 GB as an XISO, 1.5 GB compressed).
[ConsoleMods' guide to ISO tools](https://consolemods.org/wiki/Xbox:ISO_Extraction_%26_Repacking) lists the
tools that convert between these.

## The installer page

**[santibros.github.io/SpiderMan2-2004-NX](https://santibros.github.io/SpiderMan2-2004-NX/)**, on an Android phone or a computer, in any recent
browser (Chrome, Firefox, Edge, Safari, Samsung Internet; untested on an iPhone).

1. **Choose your game:** your disc image (`.iso`, `.xiso`, `.cci`, `.cso`; for a split one, select all its parts
   at once) or only its `default.xbe`. The page reads the game's `default.xbe` from it and checks that it is the
   supported release, or (for 0.4.0 and later) another edition with its game code, or (for 0.4.1 and later) the
   European French, German and Spanish one, which it makes into the supported release with its patch (locked with
   that edition's own game code). Every version takes the same files.
2. **Choose the version**, or leave the newest, which is already picked. The menu has every release from 0.0.8 on
   and says which is recommended (the newest), which run on a Switch with known problems (0.1.0 to 0.3.0) and which
   are early tests that don't start on one (0.0.8 to 0.0.10). Under it are the version's main changes, a link to
   all its notes and what to watch out for: saved games don't load before 0.2.3, and the early tests go in a folder
   of their own, `switch/SpiderMan2Xbox-<version>`, so they never touch your saves. `?v=0.2.3` at the end of the
   page's address opens it with that version picked.
3. **Download `SpiderMan2Xbox-SD.zip`.** The page unlocks the port with your `default.xbe` and puts it in a zip with
   the `switch` folder for your SD card. It takes a few seconds.
4. Go on with [Copying it to the SD card](#copying-it-to-the-sd-card).

Your game is never uploaded: the page only downloads the locked port and does the rest in your browser. Without
the supported game's `default.xbe` the locked port can't be opened, which is why it can be in the releases at
all. On a computer, `python3 tools/lock_nro.py unlock SpiderMan2Xbox-<version>.nro.locked default.xbe
SpiderMan2Xbox.nro` does the same.

> [!TIP]
> On a phone, the page can read the game from the phone's storage, or from the Switch's SD card in a card reader
> (USB-C adapters work on most Android phones). If the browser can't see the file, copy it to the phone's
> Downloads first.

## Building the port

Instead of the installer page, the port can be built from your game on a computer. The builder makes `SpiderMan2Xbox.nro` from your own copy: it checks your copy, recompiles the game's code and
builds the port, in 10 to 30 minutes depending on the computer, plus about 10 minutes the first time to install
its tools. It needs about 2 GB of space, and room for a copy of your game when it puts the game in the SD card
folder too.

First download `SpiderMan2-2004-NX-<version>.zip` from the [Releases](../../../releases) page (under
**Assets**, not "Source code") and unzip it.

### On Windows

1. **Double-click `build-windows.cmd`** in the unzipped folder. If Windows says "Windows protected your PC",
   click **More info**, then **Run anyway**: it is a script from the zip, not a signed program.
2. **The first time only, if WSL isn't installed** (WSL is the Linux that Windows 10 and 11 can install, free,
   from Microsoft): it offers to install it, and Windows asks for permission. Then restart the computer, open
   **Ubuntu** once from the Start menu to choose a user name and a password for it, and double-click
   `build-windows.cmd` again.
3. **Choose your game** in the window that opens: your disc image (the first part, if it is split), or
   `default.xbe` from the disc's files. You can also drop your game onto `build-windows.cmd` instead.
4. **Wait.** The first time it installs the tools inside Linux and asks once for the Linux password you chose;
   then it builds.
5. When it's done, the folder **`SD card`** opens beside `build-windows.cmd`. Its `switch` folder has the
   port and your game in it, ready for [the SD card](#copying-it-to-the-sd-card).

The Windows builder is new in 0.1.0. If it stops, its message says why, and the
[same steps by hand](#on-windows-by-hand) always work.

### On Linux

On Ubuntu or Debian, one command in the unzipped folder, pointing at your game (a disc image, the first part
of a split one, the game's folder, or `default.xbe`):

```sh
bash build.sh --copy-game "/path/to/Spider-Man 2.iso"
```

The first time it offers to install what it needs (git, cmake, ninja, g++ and devkitPro's Switch tools, with
`sudo`; `--yes` installs them without asking). `--copy-game` puts your game into the SD card folder it makes,
`out/sd/switch`, too; without it, you copy the game yourself. On another distribution,
[install the tools by hand](#installing-the-tools-by-hand) first.

### Installing the tools by hand

What `build.sh` installs by itself on Ubuntu and Debian (other distributions have the same packages under
similar names):

1. **The build tools:**
   ```sh
   sudo apt install git cmake ninja-build g++ wget meson bison flex python3-mako
   ```
2. **devkitPro's Switch tools** ([devkitPro's instructions](https://devkitpro.org/wiki/devkitPro_pacman)):
   ```sh
   wget https://apt.devkitpro.org/install-devkitpro-pacman
   chmod +x ./install-devkitpro-pacman
   sudo ./install-devkitpro-pacman
   sudo dkp-pacman -Sy
   sudo dkp-pacman -S switch-dev switch-mesa deko3d dkp-meson-scripts
   ```
   Press Enter to take all the packages it offers. `deko3d` is the Switch's graphics API, which the port draws
   with; `switch-mesa` is OpenGL for the Switch, its backup. The builder makes libuam, deko3d's shader compiler,
   from its source the first time (meson, bison, flex and python3-mako are for that).

### On Windows, by hand

What `build-windows.cmd` does, step by step:

1. **Install WSL with Ubuntu.** Open PowerShell as administrator, type `wsl --install`, and restart the
   computer when it asks. At the next start, Ubuntu opens and asks for a user name and password (they are
   only for this Linux).
2. **Copy the port's folder into Linux** (building inside Linux is much faster than on `C:`). Your Windows
   drives are under `/mnt/`: `C:\Users\You\Downloads` is `/mnt/c/Users/You/Downloads`. In Ubuntu:
   ```sh
   cp -r "/mnt/c/Users/You/Downloads/SpiderMan2-2004-NX-0.1.0" ~/
   cd ~/SpiderMan2-2004-NX-0.1.0
   ```
3. **Build**, pointing at your game on the Windows drive. The first time it installs the tools (on WSL it
   also makes the `/etc/mtab` link devkitPro's installer needs):
   ```sh
   bash build.sh --copy-game "/mnt/c/Users/You/Games/Spider-Man 2.iso"
   ```
4. **Find the result in Windows**: in File Explorer, type `\\wsl$` in the address bar, then open
   `Ubuntu\home\<your user>\SpiderMan2-2004-NX-0.1.0\out\sd`.

### What the builder says

| Message | What to do |
|---|---|
| `Missing: ...` and `Install them now?` | Press Enter (or `Y`) and give your password: it installs them. On a distribution without `apt`, [install them by hand](#installing-the-tools-by-hand). |
| `still missing after installing` | The installation above it says what went wrong (often no internet). Try again, or [install them by hand](#installing-the-tools-by-hand). If devkitPro is somewhere other than `/opt/devkitpro`, run `export DEVKITPRO=/where/it/is` first. |
| `this default.xbe is not the release the port supports` | Your copy is another release of the game, with other game code (another version, or an edition built apart). The port only runs the game code it was made for: open an issue with the SHA-1 and game code it printed, if you'd like that release supported. |
| `... is a compressed archive` | Extract the disc image or the game's folder from the `.zip`, `.7z` or `.rar`, and point the builder at that. |
| `default.xbe could not be read from ...` | The message says why (not an Xbox image, an Xbox 360 image, a missing part of a split image...). |
| `the PC tools did not build` / `the Switch build failed` | The log it names (`build-tools.log`, `build-switch.log`) says why. Attach it to an issue if it isn't clear. |
| `WSL cannot see ...` (Windows) | Put your game on a drive of this computer (not a network folder), and try again. |
| `the build stopped` (Windows) | The messages just above it, from Linux, say why: they are the same as the ones in this table. |

## Copying it to the SD card

1. Copy the `switch` folder to the **root** of your SD card: from `SpiderMan2Xbox-SD.zip` (unzip it, or open it
   and drag the folder out), or the one the builder made (`SD card` on Windows, `out/sd` on Linux). It merges with
   the `switch` folder that is already there, and you get `switch/SpiderMan2Xbox/`.
2. If your game isn't in it yet (from the installer page it never is; nor when you built on Linux without
   `--copy-game`), copy it into `switch/SpiderMan2Xbox/game/`: your disc image (all its parts, if it is split),
   or `default.xbe` and the `data` folder, so you have `game/default.xbe` and `game/data/game.ini`. The installer
   page needs only `default.xbe`, but the game needs all of it.

> [!CAUTION]
> The unlocked `.nro` holds code made from your copy of the game. Keep it for yourself: don't share it, post it
> or upload it.

## The first start

Hold **R** while you start any game: the Homebrew Menu opens instead of the game (title takeover). Choose
**Spider-Man 2 (Xbox)**.

> [!WARNING]
> Don't start it from the Album: there, homebrew only gets about 440 MB of memory, and the game needs about
> 1.3 GB. The port tells you if it was started that way.

Once the port has found your game, a menu drawn with the game's own art asks how to play: **Original Mode** (the
game exactly as it was released on the Xbox) or **Remaster Mode** (with photo mode, the achievements, 16:9 and the
rest of the port's additions). **Up/Down** picks one, the game's **A** (the bottom button) or **+** starts it, and
**Y** (the top button) opens the settings: your game file, the graphics API, the overclock (off unless you choose
it), your achievements and the options ([more](../README.md#before-the-game-starts)). Then the menu says
**Loading...** until the game draws its first picture. From then on the game is drawn by the Switch's graphics chip,
every frame. The game is in the console's language (below).

- **Quit:** hold **+ and −** together for one second.
- **Sound off:** hold **L** while the port starts (until the blue screen appears).
- **The old CPU renderer:** hold **R** while the port starts. It shows a still picture every few seconds, but
  it doesn't use the graphics chip: try it if the picture is wrong or the port stops right after the blue
  screen, and say so in your report.
- **No render thread:** hold **ZR** while the port starts. The graphics chip then gets its work from the
  game's own thread: slower, but a way to tell whether a problem comes from the render thread.

The buttons held at start last for that start only; the [debug menu](#the-debug-menu) keeps the same choices
for every start.

## The debug menu

Hold **ZL + ZR** and press **−** (in any order) to open the port's settings over the game; the same
combination, **B** or **+** closes it. **Up/Down** picks a setting, **Left/Right** or **A** changes it, and the
touch screen works too. While it is open the game gets no input (it keeps running: press **+** first to pause
it). Each setting has a line of help, and an orange note when the chosen value costs something (heat, battery,
speed). The bottom line shows the frame rate, the time of a frame and the draw calls right now.

- **Language**: Auto (the console's), English, Español, Français, Deutsch or Italiano, from the next start.
- **Voices**: Auto (the language's, if your copy has those voices; else your copy's own) or any language your copy
  has voices in, from the next start. The menu says which.
- **Resolution**: 480p (the Xbox's), 720p or 1080p: the whole game and its movies drawn with that many pixels.
  720p fills the handheld screen pixel for pixel; 1080p, for docked play, is drawn bigger and shrunk (in handheld
  mode it draws 720p, the screen's own). More work for the GPU, which the Auto GPU clock raises: if the frame rate
  drops, go back a step.
- **Screen**: 4:3 with black, blurred, spider-web or suit sides (the web in the suit's red, blue and black), on a
  2000s CRT TV (silver, stereo speakers, A/V inputs, a flat-faced tube) or a 70s one (a wooden cabinet with knobs and
  a speaker, the picture with rounded corners and scanlines), or
  16:9, the game's own hidden widescreen camera: **16:9, wide view**, with more of the city at the sides and the
  HUD, menus and movies kept 4:3 in the middle, or **16:9, close view**, with Spider-Man and the city a third bigger
  and the HUD and menus a tenth bigger. In both the letterboxed cutscenes fill the width.
- **CRT filter**: Off, Light or Strong, the picture as on an old CRT television (scanlines, the screen's red, green
  and blue stripes, a soft glow, darker edges; Strong also curves the glass), with any Screen choice.
- **Upscaling** (Smooth or Sharp) and **Texture filtering** (Standard or Anisotropic 4x to 16x; anisotropic is much
  more work for the graphics chip in the city, so try Standard first if the frame rate drops).
- **Vibration**: Off, Low, Medium or High, on Joy-Con or a Pro Controller (the Switch Lite has no rumble of its
  own). A rumble the game leaves on stops after 2 seconds.
- **CPU, GPU and memory clocks**: Auto (the default), stock, or one of the rates Nintendo's own performance
  profiles use (up to 1785 MHz CPU, 768 MHz GPU, 1600 MHz memory). Auto is 1785 MHz CPU and 1600 MHz memory, and
  for the GPU 460.8 MHz at 480p in handheld mode, 768 MHz at 720p and docked. The console's own clocks come back
  while the port is in the HOME menu and when it closes. Stock uses less battery.
- **Frame-rate counter**: off, FPS, or full (also the time of a frame, the draw calls, the clocks, the memory),
  in the top left corner.
- **Sound volume**, **renderer** (GPU or CPU), **render thread**, and the **start-up log** (the newest log
  lines on the start screen instead of "Loading...", for a photo when the game doesn't start).

Changes are saved at once in `switch/SpiderMan2Xbox/settings.ini`. To go back to the recommended settings,
choose **Restore recommended settings**, or delete the file.

## Language

The game takes the console's language (System Settings → System → Language). With English, Spanish (Spain or
Latin America), French (France or Canada), German or Italian, its menus and subtitles are in that language,
from the texts every disc has (Italian right since 0.4.0); with any other language, in English. To play in another
language than the console's, set **Language** in the debug menu and start the port again.

The voices are your copy's: each edition's disc has only its own. The US disc has English voices; the European
discs French, German and Spanish (Spain's dub) on one, Italian on another. With **Voices** on Auto the characters
speak the menus' language when your copy has those voices, else your copy's own; or set **Voices** to any language
your copy has, apart from the text (Spanish voices with English text, say). The debug menu says which voices your
copy has.

## Saves

Your saves are in `switch/SpiderMan2Xbox/save/`: the game's saves in `save/progress/` (what the Xbox keeps in
`E:\UDATA` for this game) and its own data in `save/data/` (`E:\TDATA`). Back the `save` folder up from time to
time, and copy it back to restore; updates don't touch it. The port keeps a copy of it too, in
`sdmc:/config/SpiderMan2Xbox/save/`, up to date a few seconds after each save: when `save/progress` has no saves at
start (an update that replaced the whole folder, for one), the copy is put back by itself. To start over, choose
**New Game** in the game's save menu, or delete both. The rest of the Xbox's hard disk (its cache drives) and the
shader list are in `cache/`, which can be deleted at any time: it is made again at the next start.

Before 0.2.3 the game saved but could not load its saves ("UNABLE TO LOAD SPIDER-MAN 2 SAVED GAME"). The saves
were written whole, and 0.2.3 loads them.

## Updating

Open the [installer page](#the-installer-page) again (it always has the newest version, and every earlier one in its version menu) and copy the new zip's
`switch` folder over the old one, or build the new version the same way and copy its `out/sd/switch` folder.
`game/` and `save/` stay as they are, and so does the shader list in `cache/`. Versions before 0.1.0 kept everything in `hdd/`: at the first start of 0.1.0 the saves
in it are moved to `save/`, `hdd/` becomes `cache/`, and `shaders.cache` moves into it. If a save is in both
places, the one in `hdd/` stays where it is and is used, and the log says so.

To go back to an older version, choose it in the installer page's version menu and copy its zip's `switch` folder
over the same way. Saved games don't load before 0.2.3: back up `save/` first. The early tests 0.0.8 to 0.0.10 come
in a folder of their own, `switch/SpiderMan2Xbox-<version>`, which needs your game in its `game/` too: in the main
folder their `hdd/` would sit beside your `save/`, and a newer version could go on using the save in `hdd/`.

## Troubleshooting

| What you see | What to do |
|---|---|
| **The builder stops while installing the tools** ("the build stopped" right after Ubuntu's packages) | It could not download devkitPro's tools; since 0.2.3 it says why, and tries three times. Check that Linux is online, then start the builder again; a VPN, antivirus or network that blocks `apt.devkitpro.org` causes it too, so try another network. By hand, in Ubuntu: `wget https://apt.devkitpro.org/install-devkitpro-pacman`, `chmod +x install-devkitpro-pacman`, `sudo ./install-devkitpro-pacman`, `sudo dkp-pacman -S switch-dev switch-mesa deko3d dkp-meson-scripts`, then the builder again. |
| **Game not found** | Your game isn't in `switch/SpiderMan2Xbox/game/`, or it is in a form the port doesn't read. The screen lists the files it found and why each can't be used. See [the formats](#the-formats-the-port-reads). |
| **The data folder is missing** | The contents of `data` are directly in `game/`. Make a folder named `data` there and move `game.ini`, `movies`, `packs` and `sound` into it. |
| **A different release of the game** | Your copy's game code isn't the one the port was built from (the screen names its regions, SHA-1 and game code). It would most likely crash: press **+** to go back. The builder normally catches this; this happens when the `.nro` was built from another copy. |
| **Another game or version** | The image in `game/` holds another game, or another version of this one. |
| **Not enough memory in this mode** | Start the port with **R + a game**, not from the Album. |
| **The game did not start** | The newest file in `logs/` says why. |
| **The screen freezes** | Take a photo of the screen, restart the console (hold POWER for 12 seconds), and send the `logs` folder. Then try once holding **L** at start (no sound), once holding **ZR** (no render thread) and once holding **R** (the CPU renderer), and say which ones still freeze. If it freezes on "Loading...", turn on **Start-up log** in the [debug menu](#the-debug-menu) (or in `settings.ini`: `startup_log=on`), so the photo shows how far it got. |
| **The picture is wrong** (missing, black, flickering, wrong colours) | Take a photo and send the `logs` folder. Then try holding **R** at start (the CPU renderer): if that picture is right, the problem is in the GPU renderer. |
| **It runs slowly** | Turn on the frame-rate counter in the [debug menu](#the-debug-menu), and check that the clocks are on Auto there and Texture filtering on Standard. At 720p or 1080p, try a lower Resolution. Send the `logs` folder: every 5 seconds the log has `perf:` lines that say where the time goes. |
| **It doesn't vibrate** | The Switch Lite has no rumble motor: use Joy-Con or a Pro Controller. Check that **Vibration** isn't Off in the [debug menu](#the-debug-menu), and that the controller's vibration is on in the console's System Settings. |
| **The game is in the wrong language** | It follows the console's language, read at start. Set **Language** in the [debug menu](#the-debug-menu) and start the port again. The voices are your copy's: the US disc only has English ones (see [Language](#language)). |
| **It stutters** (short freezes while playing) | Mostly the first time through a place, while the graphics driver builds the shaders it needs; they are kept in `cache/shaders.cache` and built at the start the next time. Send the `logs` folder if it goes on: a `hitch:` line names each stutter and what took the time. |
| **An Atmosphère error screen** | Send the newest file in `atmosphere/crash_reports/` and the `logs` folder. |

## Reporting a bug

Open an [issue](../../../issues/new/choose) and attach the `switch/SpiderMan2Xbox/logs` folder (zip it), with
`crash.txt` if there is one, and a photo of the screen if it helps. Say which port version, which firmware and
Atmosphère version, and what format your game is in. **Never attach game files** or the `.nro` you built.

## Glossary

| Word | Meaning |
|---|---|
| **XBE** | The Xbox's program file format. `default.xbe` is the game's program; the port is made from it, and unlocked with it. |
| **Locked .nro** | The release's port, encrypted (AES-256-GCM) with a key made from the supported `default.xbe` (from 0.4.0, its game code, which other editions of the same code share): of no use without the game. The installer page unlocks it. |
| **XISO** | A disc image with only the game partition of an Xbox disc. |
| **Full disc dump** | A disc image of the whole disc (the video partition first, then the game partition), as Redump's are. |
| **CCI**, **CSO** | Compressed Xbox disc images, made by Repackinator, read by Cerbios (CCI) and StellarOS (CSO). |
| **Split image** | An image cut into parts (`name.1.iso`, `name.2.iso`, ...) so each fits FAT32's 4 GB limit. |
| **FAT32**, **exFAT** | The two file systems an SD card can have on the Switch. FAT32 can't hold files over 4 GB. |
| **Title takeover** | Starting the Homebrew Menu by holding R while you start a game: homebrew then gets the game's memory. |
| **emuMMC** | A copy of the console's system on the SD card, so homebrew doesn't touch the real one. |
| **`.nro`** | A homebrew program for the Switch. |
| **devkitPro** | The free toolchain used to build Switch homebrew. |
| **WSL** | Windows Subsystem for Linux: a real Linux inside Windows. |
| **Static recompilation** | Translating a program's code to another processor ahead of time, instead of while it runs. |
