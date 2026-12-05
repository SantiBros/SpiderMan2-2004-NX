<div align="center">

[![English](https://img.shields.io/badge/lang-English-dc1e2e?style=for-the-badge)](README.md)
[![Español](https://img.shields.io/badge/idioma-Espa%C3%B1ol-1c2233?style=for-the-badge)](README.es.md)

<img src="docs/images/banner.jpg" alt="Spider-Man 2 (original Xbox, 2004) for Nintendo Switch, an unofficial homebrew port" width="100%">

# Spider-Man 2 (Xbox) for Nintendo Switch

**An unofficial homebrew port of the original Xbox version of *Spider-Man 2* (Treyarch, 2004) to the Nintendo Switch.**<br>
The game's own code, recompiled ahead of time for the Switch's processor, with the Xbox's system rebuilt
around it. Bring your own copy of the game, unlock the port with it in your browser (on your phone too), and
swing through New York.

[![Latest release](https://img.shields.io/github/v/release/SantiBros/SpiderMan2-2004-NX?include_prereleases&style=for-the-badge&label=download&color=dc1e2e&logo=github&logoColor=white)](../../releases)
[![Downloads](https://img.shields.io/github/downloads/SantiBros/SpiderMan2-2004-NX/total?style=for-the-badge&label=downloads&color=1c2233)](../../releases)
![Status: playable](https://img.shields.io/badge/status-playable-2ea043?style=for-the-badge)
![Nintendo Switch homebrew](https://img.shields.io/badge/Nintendo%20Switch-homebrew-1c2233?style=for-the-badge)
![Original Xbox, 2004](https://img.shields.io/badge/original%20Xbox-2004-1c2233?style=for-the-badge)
![Atmosphère](https://img.shields.io/badge/CFW-Atmosph%C3%A8re-1c2233?style=for-the-badge)
[![License: MIT](https://img.shields.io/badge/license-MIT-1c2233?style=for-the-badge)](LICENSE)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-support%20the%20port-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/S4I32A0WMU)

**[⬇ Installer page](https://santibros.github.io/SpiderMan2-2004-NX/)** · [Install](#how-to-install) · [Controls](#controls) · [Debug menu](#debug-menu) · [Status](#status) · [FAQ](#faq) · [Troubleshooting](docs/INSTALL.md#troubleshooting) · [Changelog](CHANGELOG.md) · [How it works](docs/TECHNICAL.md)

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/S4I32A0WMU)

<img src="docs/images/thanks-1000.jpg" width="100%" alt="Community milestone: 1,000+ downloads and counting. Thank you! To everyone who played the port, tested it on their console, reported a bug with their logs folder or shared it: this milestone is yours.">

**Thank you, web-slingers! 🕸️**<br>
Release after release, the port has now reached 1,000 downloads. Every `logs` folder, every test on another console,
every photo of a bug and every share made the next version better.

If you're enjoying the port, a ⭐ on this repository helps more players find it. And if something breaks, open an
[issue](../../issues) with your `logs` folder: that's where the next fix begins.<br>
**See you swinging through New York!**

</div>

> [!IMPORTANT]
> **No game files are included, not in this repository and not in the releases.** You need your own
> copy of *Spider-Man 2* for the **original Xbox**. The releases hold the port **locked**: it only opens with
> your game's `default.xbe`, on the [installer page](https://santibros.github.io/SpiderMan2-2004-NX/) in your browser (an Android phone or a
> computer), or you build it from your game on a computer. Please don't ask for game files in issues, and
> never upload them, or the unlocked `.nro`, anywhere: it contains code made from the game.
>
> This port is for the **original Xbox version (2004)** only. The PlayStation 2, GameCube, PC, Game Boy
> Advance, Nintendo DS and PSP versions are different programs and don't work, and neither do the
> newer *Spider-Man* games.

> [!NOTE]
> **Playable on the Switch.** The port has been played on a Switch Lite, in handheld mode: 0.1.0 ran smoothly at
> 480p, at the game's own pace of 30 frames a second, with its music, sound effects and voices. 0.2.0 and 0.2.1 were
> reported slow and freezing, above all in 16:9: their logs show the game waiting for the SD card. 0.2.2 and 0.2.3
> fix that, and [reports](#help-wanted-testers) on how it runs are welcome, as on playing docked, not confirmed
> on a console yet. Saved games didn't load before 0.2.3. 0.3.0 was reported much slower than 0.2.3: its log shows
> long pauses while shaders were built, which 0.3.1 fixes.

> [!TIP]
> **New in 0.5.1: the button icons are the Switch's, a controls page in the pause menu and a medium overclock.** The game's prompts now show the Switch button to press: with the default layout by position its A
> shows **B**, the triggers show **ZL** and **ZR**, Start and Back show **+** and **−**. On the pause screen, **−**
> opens a page with every control, the port's own combinations (photo mode, the HUD, the port's menu) and photo
> mode's. The Recommended overclock is now a medium one, as in the Pepperland port: CPU at 1581 MHz, GPU at 614.4 MHz, the
> memory as it is. OpenGL draws the game by default again: deko3d stays as an experimental choice, as its first
> start closed the port on a Switch Lite. Each of the new things can be turned off on the Remaster page.

> [!TIP]
> **New in 0.5.0: photo mode, a button for the HUD, 54 achievements and the deko3d renderer.** Hold **−** and press
> **L3** to stop the game and fly a free camera around the scene, with zoom and six filters (black and white, sepia,
> comic, vintage, noir, vivid); the Switch's Capture button saves the picture. Hold **−** and press **R3** to hide or
> show the HUD while you play. The game's 40 awards are now achievements, with 14 more of the port's own, each with a
> pixel-art icon: a notice pops up as each one unlocks, and the debug menu lists them all. And the port can draw with
> **deko3d**, the Switch's own graphics API, which asks less of the CPU than OpenGL (experimental from 0.5.1, with
> OpenGL the default). **[Before the game starts](#before-the-game-starts)**, a menu drawn with the game's own art lets
> you play in **Original Mode** (the game exactly as it was released on the Xbox) or **Remaster Mode** (with all of
> the above), and choose your game file, the graphics API, the overclock (off unless you turn it on) and the other
> settings, or look at your achievements.

> [!TIP]
> **New in 0.4.1: the European French, German and Spanish disc works.** "Spider-Man 2 (Europe) (Fr,De,Es)" is a
> later build of the game than the US one, so 0.4.0 turned it away; now the installer page and the port make its
> `default.xbe` into the supported one with a small patch, locked with your own game, and play its own voices and
> movies. Set **Voices** to Français, Deutsch or Español, with the text in any language.
>
> **New in 0.4.0: updates from inside the port, voices in another language, European editions, a closer 16:9 and
> the Switch's button layout.** The debug menu's new **Update** row downloads the newest version from its GitHub
> release (each update counts as a download there), unlocks it on the console with your own game and installs it: no
> computer or phone needed after this one. **Voices** picks the characters' language apart from the text's, from the
> voices your copy has: the European discs have French, German and Spanish, or Italian ones. A **European edition**
> works when its game code is the US one's (the port and the installer page check it), and from 0.4.1 the French,
> German and Spanish one in any case. **16:9, close view** shows
> Spider-Man and the city a third bigger, with a HUD a tenth bigger. The new **Buttons** setting maps A to A, B to B,
> X to X and Y to Y if you prefer the Switch's letters to the Xbox's positions. In 16:9 the cutscenes now fill the
> screen and the minimap's pins sit on the map again, and Italian text no longer shows French.
>
> **New on the installer page: every version to choose from.** Its version menu has every release from 0.0.8 to
> 0.3.1, with the newest already picked. Each one shows whether it is recommended, runs with known problems or is
> an early test that doesn't start on a Switch, its main changes and what to watch out for. And step 1 now lists
> every kind of file it takes.
>
> **New in 0.3.1: smoother than 0.3.0.** A 0.3.0 log showed the game stopping for up to 2 seconds at a time, the
> counter dropping to 1–14 frames a second, while shaders were built: the list of them the port keeps had been
> thrown away. 0.3.1 keeps it. It also drops a GPU measurement 0.3.0 made at every frame, which on the Switch's
> driver can make the processor wait for the graphics chip, and the CRT filter and the CRT TV cost nothing while off.
> And a new 4:3 decoration: a **2000s CRT TV**, silver, with stereo speakers, the A/V inputs and a flat-faced tube,
> like the TVs the game was played on.
>
> **New in 0.3.0: install from your phone, and the 16:9 map fixed.** No computer needed any more: the
> [installer page](https://santibros.github.io/SpiderMan2-2004-NX/) unlocks the port with your own game in your browser, on an Android phone or
> a computer, and gives you the folder for your SD card. In 16:9 the city map's icons (Spider-Man, the blue stars,
> the $ icons) now sit on their places and move with the map, and the blurred sides of 4:3 cost less at 720p and
> 1080p. And for the retro look: a **CRT filter** (scanlines, the screen's colour stripes, glow, curved glass), and
> a new 4:3 decoration, **CRT TV**, the picture on an old television with its wooden cabinet and knobs.
>
> **New in 0.2.3: saved games load, and 16:9 doesn't freeze.** Saves were written but never loaded back ("unable
> to load saved game"): they load now, the ones already on your card too, and a copy of them is kept in
> `sdmc:/config/SpiderMan2Xbox/save/` in case an update replaces the folder. And a tester's logs from 0.2.1
> showed 16:9 freezing for up to 4 seconds while the game waited for the SD card to write the log: no game thread
> writes to the card any more.
>
> **New in 0.2.2: 16:9 without the slowdown.** In 16:9 the port wrote a line to its log on the SD card several
> times a frame, and the game waited for each write. That is gone, and no log line waits for the card any more.
> And a new decoration for 4:3: **suit sides**, the web in the suit's red, blue and black.
>
> **New in 0.2.1: faster.** The port sets the clocks for the game by itself (**Auto**, the new default), keeps the
> HUD 4:3 in 16:9 for much less, and at 720p and 1080p enlarges only the main picture. 1080p is now for docked play.
>
> **New in 0.2.0**
> - **Sharper picture**: draw the game, its movies included, at **720p** (pixel for pixel on the handheld screen)
>   or **1080p**, from the debug menu, instead of the Xbox's 480p.
> - **Full screen 16:9, nothing stretched**: the game has a widescreen camera of its own that Treyarch never
>   switched on. The port turns it on: more of the city at the sides, while the HUD, menus and movies keep
>   their 4:3 shape in the middle.
> - **Or 4:3 with something at the sides** instead of black bars: the picture blurred, or a spider web.
> - **Vibration** on Joy-Con and the Pro Controller, Off, Low, Medium or High. A rumble the game leaves on stops
>   by itself after 2 seconds.
> - **Sharper upscaling** and **anisotropic filtering**, for crisper movies and streets in the distance.
>
> All the details are in the [changelog](CHANGELOG.md).

## Screenshots

<p align="center">
  <img src="docs/images/clips/rooftop.webp" alt="A few seconds of play: Spider-Man lands on a rooftop at night, runs and climbs a glass building" width="720">
</p>
<p align="center"><sub>A few seconds of play on the first rooftops.</sub></p>

<table>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/city.jpg" alt="Spider-Man on a rooftop at dusk, with the HUD" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>The first rooftop, at dusk</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-modes.jpg" alt="The first page of the menu before the game, drawn with the game's own art: Original Mode, the game as released on the Xbox, and Remaster Mode, chosen, with photo mode, 54 achievements, the HUD button, 16:9, higher resolutions and filters"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-remaster.jpg" alt="The Remaster page of the menu before the game: each of Remaster Mode's functions with On or Off, photo mode turned off and the rest on"></td>
  </tr>
  <tr>
    <td align="center"><sub>New in 0.5.0: Original or Remaster, chosen at every start in a menu drawn with the game's own art</sub></td>
    <td align="center"><sub>Each Remaster function on or off on its own, here photo mode off</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/photo-mode.jpg" alt="Photo mode: the game stopped on a rooftop seen from a free camera, in sepia, with the controls in a bar at the bottom" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.5.0: photo mode (− + L3), a free camera with zoom and filters; Up hides the bar</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/photo-filters.jpg" alt="The same rooftop in photo mode's six filters: black and white, sepia, comic, vintage, noir and vivid" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>Photo mode's six filters</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/hud-styles.jpg" alt="The HUD's corner in the game in each of its eight looks: Original, 2002 Game with a portrait and a bar, 2002 Style, 2004 PSP with green arcs, 2004 PSP Style with green health, E3 with a silver ring, HD, and HD with its ring in red" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.5.0: the HUD styles, drawn at every start from your own copy's HUD</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/achievement-unlocked.jpg" alt="A notice at the top of the screen: achievement unlocked, Friend to Children, with a balloon icon"></td>
    <td width="50%"><img src="docs/images/screenshots/achievements.jpg" alt="The debug menu's list of achievements, each with its pixel-art icon, the unlocked ones in colour with the day"></td>
  </tr>
  <tr>
    <td align="center"><sub>New in 0.5.0: an achievement unlocked</sub></td>
    <td align="center"><sub>Every achievement, in the debug menu</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-comic.jpg" alt="The first rooftop at 720p in 4:3, with comic book pages at the sides: halftone panels, an impact burst, rooftops at dusk, speed lines"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-skyline.jpg" alt="The same in 4:3 with New York at night at the sides: the moon, stars and buildings with lit windows"></td>
  </tr>
  <tr>
    <td align="center"><sub>New in 0.5.0: 4:3 with comic book pages at the sides</sub></td>
    <td align="center"><sub>New York at night</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-newspaper.jpg" alt="The same in 4:3 with newspaper pages on a desk at the sides: the masthead, headlines, columns and a halftone photo of the rooftops"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-interface.jpg" alt="The same in 4:3 in a frame in the game's own interface style: navy and steel panels with cut corners and screws"></td>
  </tr>
  <tr>
    <td align="center"><sub>Newspaper pages on a desk</sub></td>
    <td align="center"><sub>A frame in the game's interface style</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/letterbox.jpg" alt="The game's 16:9 picture letterboxed inside the 4:3 one, black above and below, with the HUD in its place" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.5.0: 16:9 in 4:3, the 16:9 picture letterboxed for 4:3 televisions, like the Xbox's own Letterbox setting</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/save-states.jpg" alt="The debug menu over the game with its save state rows: State slot 1 with the day it was saved, Save state, Load state chosen, and the message Slot 1 loaded"></td>
    <td width="50%"><img src="docs/images/screenshots/debug-menu-es.jpg" alt="The debug menu in Spanish, AJUSTES DEL PORT, with the Menu language row chosen on Español"></td>
  </tr>
  <tr>
    <td align="center"><sub>New in 0.5.0: save states in the debug menu, five slots apart from the game's saves</sub></td>
    <td align="center"><sub>The port's menus in six languages: here the debug menu in Spanish</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-graphics.jpg" alt="The menu before the game starts, in the style of the game's pause menu: the Graphics page with the graphics API, deko3d, and Remaster Mode's picture settings"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-performance.jpg" alt="The Performance page of the same menu: Overclock off, the CPU, GPU and memory at the console's own clocks"></td>
  </tr>
  <tr>
    <td align="center"><sub>The menu's Graphics page: deko3d and the picture</sub></td>
    <td align="center"><sub>No overclock unless you choose one</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/launcher-screen.jpg" alt="The Screen and HUD page of the menu before the game: the Screen set to 4:3 with comic book pages, and beside the rows a preview of the whole Switch screen with comic book pages at the sides"></td>
    <td width="50%"><img src="docs/images/screenshots/launcher-screen-es.jpg" alt="The same page in Spanish, with the HUD style set to E3: the preview shows the HUD close up, a silver ring with the spider emblem in it"></td>
  </tr>
  <tr>
    <td align="center"><sub>The screen's sides and shape, with a preview</sub></td>
    <td align="center"><sub>HUD styles, previewed close up (here in Spanish)</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/wide.jpg" alt="The first rooftop in the game's own 16:9 picture at 720p, with the HUD kept 4:3" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.2.0: the game's own 16:9 camera, at 720p. More city at the sides, the HUD keeps its shape</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/sides-blur.jpg" alt="The game at 720p in 4:3 with its picture blurred at the sides"></td>
    <td width="50%"><img src="docs/images/screenshots/sides-web.jpg" alt="The swing control menu in 4:3 with a spider web at the sides"></td>
  </tr>
  <tr>
    <td align="center"><sub>4:3 with the picture blurred at the sides</sub></td>
    <td align="center"><sub>4:3 with a spider web at the sides</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-suit.jpg" alt="The first rooftop at 720p in 4:3, with the web in the suit's colours at the sides" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.2.2: 4:3 with the web in the suit's colours at the sides</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-tv.jpg" alt="The first rooftop in 4:3 inside an old CRT television: a wooden cabinet, a speaker on the left, knobs on the right, the picture with rounded corners and scanlines" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.3.0: 4:3 on a 70s CRT TV</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/screenshots/sides-tv2000.jpg" alt="The first rooftop in 4:3 inside a 2000s CRT television: silver plastic, speaker grilles on both sides, a power button, small buttons and yellow, white and red A/V inputs on the right" width="100%"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>New in 0.3.1: 4:3 on a 2000s CRT TV</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/title.jpg" alt="The title screen, PRESS START TO BEGIN"></td>
    <td width="50%"><img src="docs/images/screenshots/title-es.jpg" alt="The title screen in Spanish, PRESIONAR START PARA EMPEZAR"></td>
  </tr>
  <tr>
    <td align="center"><sub>The title screen</sub></td>
    <td align="center"><sub>The same on a console set to Spanish</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/menu.jpg" alt="The swing control menu"></td>
    <td width="50%"><img src="docs/images/screenshots/debug-menu.jpg" alt="The port's debug menu over the game, PORT SETTINGS, with the frame-rate counter"></td>
  </tr>
  <tr>
    <td align="center"><sub>Choosing the swing controls</sub></td>
    <td align="center"><sub>The debug menu (ZL + ZR + −) and the frame-rate counter; the numbers are an example</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/screenshots/start.jpg" alt="The port's start screen: SPIDER-MAN 2, Looking for the game..., the version and the buttons for the debug menu and quitting"></td>
    <td width="50%"><img src="docs/images/screenshots/not-found.jpg" alt="The port explaining what to put in the game folder"></td>
  </tr>
  <tr>
    <td align="center"><sub>The port's start screen, while it looks for your copy</sub></td>
    <td align="center"><sub>When no usable copy is found, it says what to put where</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="switch/icon.jpg" alt="The port's icon: Spider-Man's mask with the Spider-Man 2 logo" width="160"></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><sub>The port's icon in the Homebrew Menu</sub></td>
  </tr>
</table>

## Features

- **The game's real code, recompiled, not emulated.** The 26,876 functions of the game's x86 code are
  translated to C++ ahead of time and compiled for the Switch's ARM processor. The Xbox's kernel,
  Direct3D 8, DirectSound and controller interfaces are rebuilt as native Switch code
  ([how it works](#how-it-works)).
- **Drawn by the Switch's GPU.** The game's Direct3D 8 drawing goes to the Switch's graphics chip through OpenGL:
  its vertex programs and pixel combiners are translated to shaders, its textures decoded once and kept, on a render
  thread beside the game's. deko3d, the console's own graphics API, is there to try (experimental): if a start on it
  stops early, the next one uses OpenGL by itself.
- **At 480p, 720p or 1080p.** Every surface the game draws is made bigger alike, so the whole picture is
  sharper, movies included, with sharper upscaling and anisotropic filtering if you like.
- **Full screen without stretching.** The game's own hidden 16:9 camera: the wide view shows more of the city at
  the sides, with the HUD and menus kept 4:3; the close view shows Spider-Man and the city a third bigger, with a
  HUD a tenth bigger. The cutscenes fill the width. Or keep 4:3, with black, blurred, spider-web or suit-coloured
  sides, on a 2000s or a 70s CRT TV, between comic book pages, the city at night, newspaper pages or a frame in the
  game's own interface. For a 4:3 television, the 16:9 picture can also go letterboxed inside the 4:3 one.
- **[HUD styles](#hud-styles)**: the game's HUD in the looks of the HUD packs made for it (the 2002 game's, the 2004
  PSP game's, the E3 build's, an HD redraw), drawn at the start from your copy's own HUD, with a preview in the menu
  before the game.
- **[Save states](#save-states)** in the debug menu: five slots that put Spider-Man back where you saved, facing the
  same way, without touching the game's own saves.
- **[Original or Remaster, at every start](#before-the-game-starts).** A menu drawn with the game's own art (its
  front end's picture, its pause menu's frames, its fonts and button icons, read from your copy) asks how to play:
  the game exactly as it was released on the Xbox, or with everything the port adds, each addition on or off on its
  own on the Remaster page. There too: your game file, the graphics API, the overclock, your achievements and every
  other setting, with a preview of the screen and the HUD.
- **Vibration** on Joy-Con and the Pro Controller, at the strength you choose, and never left running.
- **[Photo mode](#photo-mode)** (**−** + **L3**): the game stops and a free camera flies around the scene, with zoom
  and six filters; the HUD and the port's help hide for a clean picture, and the Switch's Capture button saves it.
- **Hide the HUD** (**−** + **R3**) whenever you like, for clean views of the city; the choice is kept.
- **[Achievements](#achievements)**: the game's 40 awards and 14 of the port's own, each with its own pixel-art icon.
  A notice shows each one as it unlocks, and the debug menu lists them all, with the day each was unlocked or how far
  along it is.
- **Your copy in the format you have.** The US edition, or the European French, German and Spanish one. A disc
  image (`.iso` or `.xiso`, a trimmed XISO or a full disc dump), the compressed `.cci` (Cerbios) and `.cso` (StellarOS) images that Repackinator makes, any of
  them split into parts for a FAT32 card, or the files from the disc.
- **Installed from your phone.** The [installer page](https://santibros.github.io/SpiderMan2-2004-NX/) unlocks
  the port with your own copy in your browser and gives you the SD card folder, for the newest version or any
  earlier one. Or build it from your copy on a
  computer: on Windows `build-windows.cmd` sets up everything it needs and asks for your game; on Linux it's one
  command.
- **In your language.** The game takes the console's language: English, Spanish, French, German or
  Italian menus and subtitles, from the texts every disc has. The voices are your copy's (English on the US disc;
  French, German and Spanish, or Italian, on the European ones), in their own language if you like. The port's own
  menus speak English, Spanish, French, German, Italian and Portuguese, changed at once.
- **A debug menu** (**ZL + ZR + −**) with the resolution, the screen shape, the vibration, a frame-rate
  counter, the Switch's CPU, GPU and memory clocks (the console's own by default: the port overclocks only if you
  choose it, and only to rates Nintendo's own profiles use, given back in the HOME menu and when you quit), the
  language and the voices, the sound volume and the renderer. Saved in `settings.ini`, shared with the menu before
  the game.
- **Says what's wrong.** Missing data folder, an archive that needs extracting, an Xbox 360 image, another
  release of the game: the screen explains it in plain words.
- **Made for testing.** The log reaches the SD card several times a second, so it survives a frozen console,
  and a status line every 2 seconds says what each of the game's threads is doing. Crashes leave a report.
  The start screen can show the newest lines of the log too (the debug menu's start-up log).
- **Your saves in one folder**, `save/`, apart from the cache: back it up by copying one folder, and it's kept
  across updates, with a copy in `sdmc:/config/SpiderMan2Xbox/save/` that comes back by itself if the folder is
  ever replaced.
- **Controls mapped by position**, so the buttons the game shows are where your fingers expect them, or by letter
  (A is A, B is B) if you prefer the Switch's layout. Either way the game's button icons show the Switch's button to
  press (from 0.5.1).
- **A controls page** (from 0.5.1): on the pause screen, **−** shows every control and the port's combinations.
- **Updates from inside the port** (from 0.4.0): the debug menu's Update downloads the newest version from GitHub and
  installs it. That is the only time the port uses the internet, and only to reach GitHub.

## What you need

| | What |
|---|---|
| **Console** | A Nintendo Switch, Switch OLED or Switch Lite running [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere) with the Homebrew Menu. Use emuMMC and keep a backup of your SD card. |
| **Game** | Your own *Spider-Man 2* for the **original Xbox**, the release whose `default.xbe` has the SHA-1 `853bcb253c5baea2d7e2d9b59e5888b4c87bb402` (title ID `4156002B`, version 4). As a disc image or as the disc's files, about 1.7 GB. `build.sh` checks it for you. |
| **Phone or computer** | Any device with a recent web browser (Android, Windows, macOS, Linux; iPhone untested) for the [installer page](https://santibros.github.io/SpiderMan2-2004-NX/), and a way to copy files to the SD card. Or, to build the port yourself instead: Windows 10/11 (the builder sets up WSL by itself) or Linux, about 2 GB of space and 10 to 30 minutes. |
| **SD card** | About 2 GB free. FAT32 or exFAT (on FAT32, a disc image over 4 GB must be split). |

## How to install

> [!TIP]
> **New to Switch homebrew?** First set up your console with custom firmware (Atmosphère) and the
> Homebrew Menu: the community guide [switch.hacks.guide](https://switch.hacks.guide/) explains it step by
> step. Unsure what XBE, XISO, CCI or WSL mean? See the [glossary](docs/INSTALL.md#glossary).

<img src="docs/images/install-steps.png" alt="Install in 4 steps: open the installer page, choose your game to unlock the port and download the SD zip, copy it and your game to the SD card, start with R + any game" width="100%">

1. **Get your game as files.** A disc image of your own disc, or the files from it. PC DVD drives can't
   read original Xbox discs: [how to get them](docs/INSTALL.md#getting-your-game).
2. **Open the [installer page](https://santibros.github.io/SpiderMan2-2004-NX/)** on your phone or computer, choose your game (the disc image, all
   its parts if it is split, or just its `default.xbe`), leave the newest version picked (or choose another) and
   download **`SpiderMan2Xbox-SD.zip`**. Your game is not
   uploaded anywhere: the page unlocks the port with it in your browser, in a few seconds.
3. **Copy to the SD card.** Copy the `switch` folder from the zip to the root of your SD card, then put your game
   (the disc image, or `default.xbe` and the `data` folder) in `switch/SpiderMan2Xbox/game/`.
4. **Play.** Hold **R** while you launch any game to open the Homebrew Menu, then choose
   **Spider-Man 2 (Xbox)**.

<details>
<summary><b>Or build the port on your computer</b></summary>

Download `SpiderMan2-2004-NX-<version>.zip` from the [Releases](../../releases) page (under **Assets**) and unzip
it, then:
- **On Windows:** double-click **`build-windows.cmd`** and choose your game. The first time it sets up WSL
  and the tools by itself ([step by step](docs/INSTALL.md#on-windows)).
- **On Linux:** run, in the folder, pointing at your game (on Ubuntu or Debian it installs its tools the
  first time):
  ```sh
  bash build.sh --copy-game "/path/to/Spider-Man 2.iso"
  ```

Either way it takes 10 to 30 minutes, plus about 10 the first time, and makes a folder with the port and your
game in it (`SD card` on Windows, `out/sd` on Linux): copy its `switch` folder to the root of your SD card.
</details>

> [!WARNING]
> Always open the Homebrew Menu with **R + a game** (title takeover). From the Album, homebrew only gets
> about 440 MB of memory, and the game needs about 1.3 GB.

<details>
<summary><b>What the folder looks like on the SD card</b></summary>

```
sd:/switch/SpiderMan2Xbox/
├── SpiderMan2Xbox.nro    the port, unlocked or built with your game (never share it: it holds code made from the game)
├── README.txt            the player's guide
├── game/                 YOUR game, one of:
│   ├── Spider-Man 2.iso      a disc image (.iso .xiso .cci .cso), or all the parts of a split one
│   └── default.xbe, data/    or the files from the disc
├── save/                 YOUR saves: back this folder up
│   ├── progress/             the game's saves (the Xbox's E:\UDATA for this game)
│   └── data/                 what the game keeps for itself on the Xbox's hard disk (E:\TDATA)
├── cache/                the rest of the Xbox's hard disk and the shader list: safe to delete
├── logs/                 sm2_NNN.log and crash.txt: attach them to bug reports
└── settings.ini          the debug menu's settings (delete it for the recommended ones)
```

</details>

The [full install guide](docs/INSTALL.md) covers getting your game, the installer page, building on Windows with
WSL, updating and [troubleshooting](docs/INSTALL.md#troubleshooting).

### Updating

From 0.4.0 on, the easiest way is inside the port: open the [debug menu](#debug-menu) (**ZL + ZR + −**), go to
**Update** and press **A**; when it finds a newer version, **A** installs it and **A** again restarts the port with
it. It needs the console online.

Otherwise, or to get 0.4.0 itself, open the [installer page](https://santibros.github.io/SpiderMan2-2004-NX/) again (it always has the newest version, and every earlier one in its version menu) and copy the new zip's
`switch` folder over the old one, or build the new version and copy its `out/sd/switch` folder. Your `game/` and
`save/` folders stay as they are. Coming from a version before 0.1.0, which kept everything in `hdd/`? At the
first start your saves are moved to `save/` and the rest of `hdd/` becomes `cache/`, by themselves.

Going back to an older version? Choose it in the page's version menu and copy its zip's `switch` folder over the
same way. Saved games don't load before 0.2.3, so back up `save/` first. The early tests 0.0.8 to 0.0.10 go in a
folder of their own, `switch/SpiderMan2Xbox-<version>`, with your game copied into its `game/` too, so they never
touch your saves.

## Before the game starts

Every time the port starts, once it has found your game, it shows a menu of its own, drawn with the game's own art
read from your copy: the front end's picture and frame for the first page, the pause menu's for the settings, the
game's fonts and its button icons. None of it comes with the port.

The first page asks how to play:

| Mode | What you get |
|---|---|
| **Original Mode** | The game exactly as it was released on the Xbox: 480p, 4:3 with black sides, smooth upscaling, no CRT filter, standard texture filtering, the HUD always shown, the voices the Xbox would give it. Photo mode, the HUD button and the achievements are off, and **−** goes straight to the game. Your Remaster Mode settings are kept, untouched, for the next time. |
| **Remaster Mode** | Everything the port adds: [photo mode](#photo-mode), the HUD button, the [achievements](#achievements), 720p or 1080p, 16:9, the 4:3 sides, the CRT filter, sharper upscaling, anisotropic filtering, the voices in another language. Each of them can be turned off on its own on the **Remaster** page: Remaster Mode without photo mode, say, or with everything off but the achievements. |

**Up/Down** picks one, **A** (the game's A: the bottom button with the Xbox layout) or **+** starts it, **Y** opens
the settings, and the touch screen works too. The menu starts on the mode you chose last time. Hold **+ and −** to
quit.

The settings are pages like the pause menu's: **L** and **R** (or **ZL** and **ZR**) go from one to the next,
**Left/Right** change a setting, **B** goes back to the first page.

| Page | What's on it |
|---|---|
| Game file | Every copy of the game the port found, with its format (folder, ISO, XISO, CCI, CSO, split in parts): the ticked one is the one that starts. Files there that can't be used are listed with the reason. |
| Remaster | Each of Remaster Mode's functions, **On** or **Off**: photo mode, the HUD button, achievements, HUD styles, higher resolution, 16:9 and the 4:3 sides, 16:9 in 4:3, sharp upscaling, the CRT filter, texture filtering, the voices in other languages and the controls page. One turned off is as in Original Mode while the others stay: photo mode off, **−** and **L3** do nothing; the HUD button off, the HUD is always shown; achievements off, none unlock (the ones you have are kept); higher resolution off, 480p; and so on. Its own settings on the other pages are kept for when it's on again, and are shown as the Xbox has them, locked, while it's off. With photo mode and the HUD button both off, **−** goes straight to the game. |
| Graphics | The graphics API: OpenGL (the default), deko3d (experimental: it closed the port at its first start on a Switch Lite) or the CPU for tests. Then Remaster Mode's picture: resolution, upscaling, texture filtering. And the frame-rate counter. |
| Screen & HUD | Remaster Mode's screen: its shape and sides, the 16:9 picture letterboxed in a 4:3 one, the CRT filter, the HUD and its style. Beside them a preview of the Switch's screen as they show it, drawn with your copy's own art: the sides as the renderer draws them, the picture letterboxed or across the screen, the scanlines, the TV's tube; on the HUD rows the HUD's corner close up, in the chosen style. |
| Performance | The overclock: **Off** (the console's own clocks, the default), **Recommended** (a medium overclock: 1581 MHz CPU, 614.4 MHz GPU, 768 MHz docked, the console's memory clock) or **Custom**, each clock on its own. It works the same with deko3d, OpenGL and the CPU renderer. And the render thread. |
| Achievements | All 54 with their icons, the day each was unlocked or how far along it is. They unlock as you play in Remaster Mode. |
| Options | Language, the port's menus' language, voices, vibration, buttons, sound volume, start-up log, and the recommended settings back. |

These are the debug menu's settings, in the same `settings.ini`: a change in one shows in the other. The
[debug menu](#debug-menu) still opens in the game, in both modes; in Original Mode it shows the Remaster Mode settings
without changing them, and a setting whose Remaster function is turned off shows "turned off" and the Xbox's own.
The Remaster functions themselves are only on the menu before the game. If your copy can't be read for the game's art, the same menu is drawn with the console's
font.

## Controls

The buttons are mapped by **position**, so the button the game asks for is where it is on the Xbox controller,
and from 0.5.1 the game's button icons show the Switch's button to press (its A shows **B**, its triggers **ZL** and
**ZR**, its Start and Back **+** and **−**):

| Xbox | Switch | | Xbox | Switch |
|---|---|---|---|---|
| A (bottom) | **B** | | Left / right trigger | **ZL** / **ZR** |
| B (right) | **A** | | White / black button | **L** / **R** |
| X (left) | **Y** | | Start / Back | **+** / **−** |
| Y (top) | **X** | | Sticks, D-pad | the same |

Prefer the Switch's letters? The **Buttons** setting (the menu before the game's Options page, or the
[debug menu](#debug-menu)) has a **Switch layout**: the game's A is the Switch's A, B is B, X is X and Y is Y, and
the icons follow.

In Remaster Mode, **−** on the pause screen opens a page with all of this: the game's controls, the port's
combinations and photo mode's; **−**, **+** or **B** close it.

Hold **−** and press **R3** (click the right stick) to hide or show the HUD; hold **−** and press **L3** for
[photo mode](#photo-mode). A quick press of **−** alone still reaches the game.

Hold **+ and −** together for one second to quit. Hold **ZL + ZR** and press **−** for the port's
[debug menu](#debug-menu).

To find where a problem comes from, hold one of these while the port starts: **L** turns the sound off,
**ZL** draws with OpenGL when deko3d is chosen, **R** uses the old CPU renderer (a still picture every few seconds,
without the graphics chip), **ZR** keeps the graphics work on the game's own thread (no render thread). They last
for that start only. If you try deko3d and the picture looks wrong, start once holding **ZL** and set **Renderer**
back to OpenGL (and please [tell us](#help-wanted-testers)).

## Photo mode

Hold **−** and press **L3** while you play (not in menus, cutscenes or loading): the game stops where it is, the HUD
hides and a free camera takes over. A bar at the bottom shows the controls:

| Control | What it does |
|---|---|
| Left stick | Move the camera |
| Right stick | Look around |
| **ZL** / **ZR** | Down / up |
| **L** / **R** | Zoom out / in (up to 4x) |
| D-pad left / right | The filter: none, black and white, sepia, comic, vintage, noir, vivid |
| D-pad up | Hide or show the bar, for a clean picture |
| **R3** | The camera back where it started |
| **+**, or **−** + **L3** | Back to the game |
| Capture button | Saves the picture in the console's album |

The camera stays within about 20 metres of where photo mode opened, as the game only has the city around its own
camera loaded. Opening photo mode and trying every filter unlock two of the port's achievements.

## Achievements

The game's own 40 awards (its pause menu's Awards: every pizza delivered, every token found, 25 balloons returned,
the bosses beaten, the hero point ranks...) become achievements the moment the game gives them, and the port adds 14
of its own from the game's statistics and from photo mode: 1,000 web swings, 1,000 jumps, a 20-hit combo, 10
knocked-out enemies hung from lampposts, a swing from a helicopter, 100 bullets dodged, 10 falls into the water, 100
pedestrians bumped into, 10 pizzas delivered, 1,000 enemies beaten, 50% and 100% of the game, photo mode and its
filters. Each has a pixel-art icon of its own.

A notice at the top of the screen shows each one as it unlocks, in the game's language (English, or Spanish when the
game's text is Spanish). The debug menu's **Achievements** row lists them all: unlocked ones in colour with the day,
the others in grey with how far along they are. They are kept in `sdmc:/config/SpiderMan2Xbox/achievements.txt`, for
every save on the console; loading a save that already has awards unlocks them at once, with a single notice.

## HUD styles

In Remaster Mode the HUD can take the looks of the HUD packs made for the game (as SM2 Enhanced offers them). They
are made at every start from your copy's own HUD texture, so none of the game's art comes with the port, and the game
draws its HUD as always, with the texture in the chosen style. Choose one in the debug menu or on the **Screen & HUD**
page of the menu before the game, where the preview shows it.

| Style | The look |
|---|---|
| Original | The game's own. |
| 2002 Game | The 2002 game's: a portrait (the game's mask icon, half blue) beside a web-line bar, flat white and red. |
| 2002 Style | The ring dark grey with the mask in it, a thicker white arc and a darker red one. |
| 2004 PSP | The 2004 PSP game's: the mask big in a thin dark ring, a thin white arc, health in green. |
| 2004 PSP Style | The game's ring with the mask in it, health in green. |
| E3 | The E3 build's: a silver ring with the spider emblem in it, a yellow arc inside it, salmon red health. |
| HD | The game's own HUD redrawn cleaner and sharper. |
| HD, alternative colour | The same with the ring in red. |

## Save states

The debug menu saves and loads states, as the Wind Waker HD port does: **State slot** picks one of five slots,
**Save state** keeps where Spider-Man stands, his facing and the camera, and **Load state** puts him back there, the
game going on from that spot. A slot is a small file in `states/`, beside the `.nro` (`slot1.sm2s` to
`slot5.sm2s`), with the day it was made and the story's chapter: it is never one of the game's saves, which are
not touched. A state saves and loads only while you play (not in menus, cutscenes or loading) and loads in the
chapter it was made in; the story, your progress and the game's saves stay as they are. The menu says what happened
each time. It works in both modes.

Why not a snapshot of everything, as an emulator's states? The port runs the game's code translated to the Switch's
processor, which keeps the game's state in the Switch's own registers and stacks as it runs: a snapshot of the
game's memory could not be loaded back into it safely. These states keep what a player wants back, where Spider-Man
was, the way the Wind Waker HD port's portable states keep Link's.

## Debug menu

Hold **ZL + ZR** and press **−** (in any order) to open it; the same, **B** or **+** close it. **Up/Down**
picks a setting, **Left/Right** or **A** changes it, and the touch screen works too. While it is open the
game gets no input (press **+** first if you want the game paused). Changes are saved at once in
`settings.ini` beside the `.nro`.

| Setting | Choices | What it does |
|---|---|---|
| Mode | Original, Remaster | The mode this start plays in, chosen in the [menu before the game](#before-the-game-starts). In Original Mode the Voices, Resolution, Screen, Upscaling, CRT filter, Texture filtering and HUD rows show the Xbox's own and don't change, so your Remaster Mode settings stay as they are. |
| Menu language | Auto, English, Español, Français, Deutsch, Italiano, Português | This menu's and the menu before the game's language, changed at once. Auto follows the Language setting when it names one, else the console's language (Portuguese too, which the game itself doesn't have). |
| Language | Auto, English, Español, Français, Deutsch, Italiano | The game's menus and subtitles, in any of its five languages from any disc. Auto follows the console; a language the game doesn't have is English. From the next start. |
| Voices | Auto, English, Español, Français, Deutsch, Italiano | The language the characters speak (the lip sync follows). A disc has only its edition's voices: the US one English, the European ones French, German and Spanish, or Italian; the menu says which your copy has. Auto speaks the menus' language when your copy has those voices, else your copy's own. From the next start. |
| Resolution | 480p (the console's), 720p, 1080p (docked) | How many pixels the game and its movies are drawn with. 720p fills the handheld screen pixel for pixel; 1080p, docked, is drawn bigger and shrunk, with smoother edges (in handheld mode it draws 720p, the screen's own). More work for the GPU, which the Auto GPU clock raises. |
| Screen | 4:3 black sides, 4:3 blurred sides, 4:3 web sides, 4:3 suit sides, 4:3 2000s CRT TV, 4:3 70s CRT TV, 4:3 comic book pages, 4:3 city at night, 4:3 newspaper pages, 4:3 game interface, 16:9 wide view, 16:9 close view | The picture keeps its shape. 16:9 uses the game's own wide camera: the wide view shows more of the city at the sides, with the HUD and menus 4:3 in the middle; the close view shows Spider-Man and the city a third bigger (a little less above and below), with the HUD and menus a tenth bigger. In both the letterboxed cutscenes fill the width. The 4:3 sides can be black, the picture blurred, a spider web, the web in the suit's red, blue and black, a 2000s CRT TV (silver, stereo speakers, A/V inputs, a flat-faced tube) or a 70s one (a wooden cabinet with its knobs and speaker, the picture with rounded corners and scanlines). New in 0.5.0: comic book pages (panels in ink, flat colours printed in dots, speed lines, an impact burst, rooftops at dusk), the city at night (the moon, three rows of buildings with lit windows, searchlights, the river), newspaper pages on a desk (the masthead, headlines, columns, a halftone photo of the rooftops) and a frame in the game's own interface (its menus' navy and steel, cut corners, yellow trim). |
| 16:9 in 4:3 | Off, Wide view, Close view | For a 4:3 television showing the middle of the Switch's picture, as the Xbox's own Letterbox setting: the game's 16:9 picture inside the 4:3 one, black above and below, nothing stretched or cut, the HUD and menus in their places (a tenth bigger in the close view). It works with every 4:3 Screen choice (the sides stay), the CRT filter and the TV's tube, and every resolution. |
| Upscaling | Smooth, Sharp | How the movies and the picture are enlarged: Sharp keeps more detail (Catmull-Rom), Smooth is the softer look of a TV. |
| CRT filter | Off, Light, Strong | The picture as on an old CRT television, with any Screen choice: scanlines, the screen's red, green and blue stripes, a soft glow on bright parts and darker edges; Strong also curves the glass. |
| Texture filtering | Standard, Anisotropic 4x, 8x, 16x | Streets and building fronts seen at a slant stay sharp in the distance. Much more work for the graphics chip in the city: if the frame rate drops, go back to Standard. |
| Buttons | Xbox layout, Switch layout | Xbox layout maps the buttons by position, as on the Xbox's controller (the game's A is the bottom button, the Switch's B). Switch layout maps them by letter: the game's A is the Switch's A, B is B, X is X, Y is Y. Either way the game's button icons show the Switch's button. |
| HUD | Shown, Hidden | The game's HUD in play: health, the map, the prompts and the game's messages. **−** + **R3** changes it while you play. |
| HUD style | Original, 2002 Game, 2002 Style, 2004 PSP, 2004 PSP Style, E3, HD, HD alternative colour | The HUD's look, at once: see [HUD styles](#hud-styles). |
| Vibration | Off, Low, Medium, High | The game's rumble on Joy-Con or a Pro Controller (the Switch Lite has no rumble of its own). A rumble the game leaves on stops after 2 seconds, and none runs while the menu is open or in the HOME menu. |
| CPU clock | Auto (1581 MHz), Stock (1020 MHz), 1224, 1428, 1581, 1785 MHz | The game's translated code and the graphics driver run on the CPU. Stock, the console's own, unless you choose another; Auto, the recommended overclock, keeps it at 1581 MHz while the game runs. |
| GPU clock | Auto, Stock, 307.2, 384, 460.8, 614.4, 768 MHz | The graphics chip. Auto is 614.4 MHz in handheld mode (460.8 MHz is the highest Nintendo uses there) and 768 MHz docked. |
| Memory clock | Auto (the console's), Stock, 1331.2, 1600 MHz | 1600 MHz is the docked memory clock; Nintendo uses it in handheld mode too. Auto leaves the console's own. |
| Frame-rate counter | Off, FPS, Full | In the top left corner. Full adds the time of a frame, the draw calls, the clocks and the memory. |
| Sound volume | 100% to 25%, Off | The game's sound, before the console's own volume. |
| Renderer | OpenGL, deko3d, CPU | OpenGL, the default, is the renderer of 0.4.1 and before. deko3d is the Switch's own graphics API, with less work for the CPU, and experimental: on a Switch Lite its first start closed the port. If a start on it stops in its first minute (a crash or a freeze), the next start uses OpenGL until you choose deko3d again. CPU is many times slower, only to tell whether a fault in the picture comes from the GPU. From the next start. |
| Render thread | On, Off | The graphics work on a core of their own (the sound has a third). From the next start. |
| Start-up log | Off, On | The newest log lines on the start screen while the game loads, for a photo when it doesn't start. From the next start. |
| State slot | 1 to 5 | The save state slot, with the day and time it was saved; its help says the story's chapter. |
| Save state | A | Saves where Spider-Man is now in the chosen slot, over what it had. See [save states](#save-states). |
| Load state | A | Puts Spider-Man back where the chosen slot was saved. |
| Achievements | A: the list | Every achievement with its icon: the unlocked ones in colour with the day, the others with how far along they are. **Up/Down** scroll, **Left/Right** a page, **B** back. |
| Update | A: check, install, restart | Asks GitHub for the newest version. A newer one is downloaded from its release (it counts among the release's downloads), unlocked here with your game's `default.xbe` like the installer page does, and put in place of the `.nro` (the old one kept as `SpiderMan2Xbox.nro.old`); A again restarts the port with it. Your saves and settings stay. Needs the internet. |

The list scrolls when it doesn't fit the screen; arrows at the right say there is more above or below.

The clocks only offer rates Nintendo's own performance profiles use. The console's own clocks come back
while the port is in the HOME menu and when it closes, and the port puts yours back after docking or sleep.
"Restore recommended settings" puts everything back to the defaults (the console's language, Auto voices, 480p, 4:3 with
black sides, smooth upscaling, standard filtering, medium vibration, the Xbox button layout, the HUD shown, the console's
own clocks, no counter, full volume, OpenGL on its own thread, the original HUD, no letterbox); the menus' language,
the mode, the game file and the state slot stay. The picture settings, the clocks and the vibration change at once, while you play. The
port doesn't overclock unless you choose it: Auto clocks (the menu before the game calls them the Recommended
overclock, a medium one from 0.5.1: CPU 1581 MHz, GPU 614.4 MHz) give the game more speed for more heat and battery.

## Status

> [!NOTE]
> **Playable.** Played on a Switch Lite in handheld mode. As with any homebrew, back up your SD card and use emuMMC.

| Part | State |
|---|---|
| The game's code on the Switch's processor | ✅ Recompiled and compiled; runs on a Switch Lite |
| Reading your copy: disc images and files | ✅ All formats checked byte for byte against the extracted files, on PC and ARM |
| Playing on a Switch | ✅ Played on a Switch Lite, in handheld mode |
| Speed | 🧪 0.1.0 played smoothly on a Switch Lite at 480p; 0.2.0 and 0.2.1 were reported slow, above all in 16:9, where their logs show the game waiting for the SD card. 0.2.2 removes 16:9's writes to the card and 0.2.3 takes every write to the card off the game's threads (Auto clocks, a lighter 16:9 and render scale came in 0.2.1); in 4:3 at 720p a tester's 0.2.1 held 30 frames a second. 0.3.0 was reported much slower: its log shows 28–30 frames a second between long pauses while shaders were built, after its shader list was thrown away; 0.3.1 keeps the list and drops a per-frame GPU measurement: to be confirmed on a console |
| Picture | ✅ OpenGL, the default: every frame, on a Switch Lite too. 🧪 deko3d (experimental, chosen in the menus): its first start closed the port on a Switch Lite; the next start goes back to OpenGL by itself |
| Button icons, controls page | 🧪 New in 0.5.1: tried on a computer with the US game; not yet on a console |
| Photo mode, HUD button, achievements | 🧪 New in 0.5.0: tried on a computer with the US game; not yet on a console |
| HUD styles, 16:9 in 4:3, the new 4:3 sides, save states, the menus' six languages, the Remaster page's switches | 🧪 New in 0.5.0: tried on a computer with the US game (each HUD style in the city, a state saved and loaded on a rooftop, the switches turned off mid-game); not yet on a console |
| 720p, 1080p, 16:9 | 🧪 New in 0.2.0, lighter in 0.2.1, the 16:9 map right in 0.3.0, the minimap, the cutscenes and the close view in 0.4.0; how fast they run on a console is to be measured |
| Updates from the port | 🧪 New in 0.4.0: checked against GitHub and with locked files on a computer; not yet tried on a console |
| Installer page | ✅ New in 0.3.0: unlocks the port in the browser, checked with every disc image format and split images; every version from 0.0.8 to 0.3.1 in its menu |
| Vibration | 🧪 New in 0.2.0: needs Joy-Con or a Pro Controller, not tried on a console yet |
| Menus, cinematics, the city | ✅ On a Switch Lite |
| Sound | ✅ Music, sound effects and voices, on a Switch Lite |
| Controls | ✅ Mapped by position; by letter with the Switch layout (new in 0.4.0) |
| Docked (TV) | 🧪 Not tried yet on a console |
| Saves | ✅ Saving and loading work since 0.2.3 (before it, saves were written but never loaded); in `save/` on the SD card, with a copy in `sdmc:/config/SpiderMan2Xbox/save/` |
| Language | ✅ The console's: English, Spanish, French, German or Italian texts (Italian right since 0.4.0); the voices your copy has, in their own language since 0.4.0 |
| Other editions | 🧪 The European French, German and Spanish disc runs from 0.4.1 (made into the US `default.xbe` by a patch): its voices, its movies and every text language, tried on a computer, not yet on a console. The English European and the Italian discs: not yet tried (an issue with their `default.xbe` SHA-1 helps) |
| Debug menu, frame-rate counter | ✅ On a Switch Lite; the clocks only offer rates Nintendo's own profiles use |
| Online | Only the debug menu's Update, to reach GitHub |

**Known issues**
- Docked play on a TV hasn't been confirmed on a console yet. Saved games didn't load before 0.2.3.
- Reported on a console, not fixed yet: **web-swinging showing only one animation**, and **wrong reflections in
  building windows**. A short video of each, with the `logs` folder, would show what to fix (the log's `swing:`
  lines say which swing animations the game picks).
- The first time through a new place can stutter briefly while shaders are built; they are kept for the next time.
- The US disc has only English voices: the other languages' voices are on the European discs.
- Only the game code above is supported (the US edition, and other editions built from the same code): other
  releases need their own recompiler config.

See the [changelog](CHANGELOG.md) for what changed in each version.

## Help wanted: testers

The port plays on a Switch Lite in handheld mode. What helps most now is more consoles and more of the game.
Reports in English or Spanish help most, with the `logs` folder:

| What | How to help |
|---|---|
| ⚡ **deko3d** (experimental) | Choose it on the Graphics page: does it start, does the picture look right, and is it faster than OpenGL (the debug menu's counter, in the same place with each **Renderer**)? If it closes or looks wrong, the next start goes back to OpenGL by itself: send the `logs` folder, with `logs/crash.txt` if there is one. |
| 📸 **Photo mode, HUD, achievements** (new in 0.5.0) | Does − + L3 stop the game with the free camera, and does + bring it back? Do the achievements unlock when the game gives its awards? |
| 📺 **Docked** | Play with the console in the dock, on a TV, and tell how it runs (the debug menu's counter shows the frame rate). |
| 🖼️ **720p, 1080p, 16:9** | Try the new resolutions and screen shapes, the 16:9 close view too: the frame rate in a busy street, and anything that looks out of place (a HUD piece or a marker off where it should be in 16:9). |
| 📳 **Vibration** | With Joy-Con or a Pro Controller: does it feel right, and does it ever keep going on its own? |
| 🕸️ **The swing and the windows** | A short video of web-swinging (does Spider-Man always use the same swing?) and of building windows whose reflections look wrong, with the `logs` folder. |
| 💾 **Saves** | Save in the game, quit, start it again and load: does your progress come back? |
| 🎮 **Further in** | How far did you get? Anything that stops, freezes or looks wrong along the way. |
| 🧊 **Freezes** | If the console freezes, take a photo, restart, and send the `logs` folder and the newest files in `atmosphere/crash_reports/`. Then try once holding **L** at start (no sound), and once holding **R** (the CPU renderer). |
| 🎨 **The picture** | A photo of anything drawn wrong, and the `logs` folder: its `perf:` lines say how fast it runs and where the time goes. |
| 💿 **Your image format** | If your `.cci`, `.cso` or split image isn't accepted, send the log: it says why. |
| 🇪🇺 **A European disc** | The French, German and Spanish one: does it play through on a console, with the **Voices** in time with the lips? The English or Italian one: does the installer page accept it? Send the log, or the SHA-1 the page shows. |

Open an [issue](../../issues/new/choose): the form asks for everything needed.

## FAQ

<details>
<summary><b>Is this an emulator?</b></summary>

**No, at least not for the game's code.** An emulator reads the game's x86 instructions one by one while it
runs (or translates them on the fly). This port uses **static recompilation**: every function of the game's
`default.xbe` is translated to C++ once, on your computer, and that C++ is compiled into a normal Switch
program. The Switch then runs the game's logic as its own code.

What the game asks the Xbox for (the kernel, files, threads, Direct3D 8, DirectSound, the controllers) is
answered by the port's own code, written for the Switch. The picture works much like a modern emulator's
graphics: the game's Direct3D commands for the Xbox's GPU are turned into deko3d (or OpenGL) commands for the
Switch's GPU, with its shaders translated. See [How it works](docs/TECHNICAL.md).
</details>

<details>
<summary><b>Why is the .nro locked? Why is there no ready-to-play download?</b></summary>

Because the `.nro` *is* the game's code, translated to the Switch's processor. Sharing it would be sharing
the game. So the releases hold it **locked**: encrypted (AES-256-GCM) with a key made from the game's own
`default.xbe`. Without your copy of the game it is useless; with it, the [installer page](https://santibros.github.io/SpiderMan2-2004-NX/)
unlocks it in your browser, on your device, and nothing of your game is uploaded. You can also build the `.nro`
from your copy on a computer instead. Either way, keep the `.nro` you get for yourself.
</details>

<details>
<summary><b>Does it work with the PlayStation 2, GameCube or PC version?</b></summary>

No. Those are different programs: each version of *Spider-Man 2* (2004) was built for its own console, and
the PC version is a different game altogether. This port runs the **original Xbox** version only. The newer
*Spider-Man* games (for example *Marvel's Spider-Man 2*, 2023) are unrelated.
</details>

<details>
<summary><b>Which release of the Xbox game works?</b></summary>

The US edition, whose `default.xbe` has the SHA-1 `853bcb253c5baea2d7e2d9b59e5888b4c87bb402` (title ID
`4156002B`, version 4). From 0.4.0 another edition works too if its **game code** is the same: the program itself
(the xbe's sections, entry point and imports, without the header and certificate that name its region), whose SHA-1
is `b3d6d36a707840a9dcc047f0302b41edc61dfee2`. A European edition built from the same code is then accepted as it
is, its voices included. From 0.4.1 the European French, German and Spanish edition works too ("Spider-Man 2
(Europe) (Fr,De,Es)", `default.xbe` SHA-1 `ad4f0d360fc5a1869005331fe50f54a711426029`): it is a later build of the
game (version 5), but its disc's data is the US one's but for its voices, its 50 Hz movies and a few texts, so a small
patch makes its `default.xbe` into the supported one, and the port plays the disc's own voices and movies. The patch
does nothing without that `default.xbe`, and is only published locked with it. `build.sh`, the installer page and the
port check your copy and tell you if yours is different.
The recompiled code matches that game code exactly; a release with other code would need its own recompiler config.
If you have another release, an issue with its SHA-1 and game code (the builder and the port print them) helps.
</details>

<details>
<summary><b>Where do I get the game files?</b></summary>

From your own disc. This project can't help with that, and issues asking for game files will be closed.
[Getting your game](docs/INSTALL.md#getting-your-game) explains the usual ways to make a copy of your own disc.
</details>

<details>
<summary><b>Which disc image formats work?</b></summary>

- **`.iso` / `.xiso`**: a trimmed XISO (what `extract-xiso` makes) or a full disc dump (the video partition
  first, as Redump's are).
- **`.cci`**: the compressed images Repackinator makes for Cerbios.
- **`.cso`**: the compressed images (version 2, LZ4) Repackinator and `ciso` make for StellarOS.
- Any of them **split** into parts (`name.1.iso`, `name.2.iso`, ... or `.1.cci`, `.1.cso`): put all the parts
  in the folder.
- Or the **files** from the disc: `default.xbe` and the `data` folder.

Every version of the port, from 0.0.8 on, reads the same formats. Not read: `.zip`, `.7z` or `.rar` archives (extract them first), Xbox 360 images, and the old zlib CSO
(version 1) made for the PSP.
</details>

<details>
<summary><b>My SD card is FAT32 and my image is over 4 GB</b></summary>

FAT32 can't hold a file over 4 GB. Use a split image (Repackinator splits by itself, and the port reads the
parts as one), a compressed `.cci` or `.cso` (this game fits in about 1.5 GB), or the disc's files. Or format the card as exFAT.
</details>

<details>
<summary><b>Does it run at full speed?</b></summary>

Yes, on a Switch Lite in handheld mode it plays smoothly at the game's own pace: 30 frames a second, as on
the Xbox. The debug menu's frame-rate counter shows it on screen, and if a busy place ever drops under 30 you
can raise the CPU clock there (up to 1785 MHz, a rate Nintendo's own profiles use). Docked play hasn't been
measured yet.
</details>

<details>
<summary><b>It was faster in 0.4. Why?</b></summary>

From 0.5.0 the port doesn't overclock unless you choose it: the console's own clocks are the default, as with any
game. 0.4.1 and before raised them by themselves (Auto), and a `settings.ini` from them is read with the console's
clocks too. For more speed, open **Performance** in the menu before the game and set **Overclock** to
**Recommended**, a medium overclock from 0.5.1 (CPU 1581 MHz, GPU 614.4 MHz), or **Custom** with the CPU at 1785 MHz
as 0.4 had it: more heat and battery use.
</details>

<details>
<summary><b>Can it fill the whole screen? Is it stretched?</b></summary>

Yes, and no. Set the debug menu's **Screen** to **16:9, wide view** or **16:9, close view**. The game was made for
4:3 TVs, but its code has a 16:9 camera that Treyarch never switched on; the port turns it on, and nothing is
stretched. The wide view widens the camera's view, so you see more of the city at the sides, and what the game draws
flat on the screen (the HUD, the menus, the text) is kept 4:3 in the middle. The close view keeps the camera's
width, as the engine's own 16:9 does: Spider-Man and the city look a third bigger, with a little less above and
below, and the HUD and menus are a tenth bigger. The cutscenes, letterboxed for the cinema, fill the width with thinner black bands;
the logos and the attract demo stay 4:3. If you'd rather keep the original 4:3 picture, the sides can be
black, the picture blurred, a spider web, the web in the suit's red, blue and black, a 2000s or 70s CRT TV, comic
book pages, the city at night, newspaper pages or a frame in the game's own interface around it. Playing on a 4:3
television? Keep a 4:3 Screen and set **16:9 in 4:3**: the 16:9 picture goes letterboxed inside the 4:3 one, as the
Xbox's own Letterbox setting did.
</details>

<details>
<summary><b>Can it run at a higher resolution?</b></summary>

Yes: the debug menu's **Resolution** draws the game at 720p (the handheld screen's own) or, docked, 1080p instead
of the Xbox's 480p, movies included (1080p in handheld mode draws 720p: the screen has no more pixels). It is more
work for the Switch's graphics chip, which the Auto GPU clock raises; if the frame rate drops, go back a step. The movies on the disc are 640×480, so they get smoother edges
rather than new detail; **Upscaling: Sharp** keeps them crisper.
</details>

<details>
<summary><b>Does it vibrate?</b></summary>

With Joy-Con or a Pro Controller, yes: set **Vibration** in the debug menu (Medium by default). The Switch Lite has
no rumble motor of its own, so on a Lite you feel it only through Joy-Con or a Pro Controller paired with it. If the
game ever leaves a rumble running, it fades out by itself after 2 seconds.
</details>

<details>
<summary><b>Can I play in Spanish?</b></summary>

Yes. The game takes the console's language: set to Spanish (Spain or Latin America), French, German or
Italian, its menus and subtitles are in that language, from the texts every disc has. The voices are the ones your
copy has: the US disc only has English ones, so they stay in English; the European disc with French, German and
Spanish has Spanish voices (Spain's dub), which the debug menu's **Voices** plays with any text. To choose another
language than the console's, use the debug menu (**ZL + ZR + −**), then start the port again.
</details>

<details>
<summary><b>Does the port go online? Can I get banned?</b></summary>

Only when you use the debug menu's **Update**, and then only to GitHub (`api.github.com`, `github.com` and
GitHub's download server): never to Nintendo. If you keep your console offline, update with the installer page
instead. Running any homebrew needs custom firmware, which is against
Nintendo's terms and can get a console banned from Nintendo's online services. Running homebrew on an emuMMC
and keeping your SD card backed up is the usual advice.
</details>

<details>
<summary><b>Where is my save, and how do I back it up?</b></summary>

In `switch/SpiderMan2Xbox/save/`: the game saves into `save/progress/` as it would on the Xbox's hard disk, and
keeps a little data of its own in `save/data/`. The port also keeps a copy in `sdmc:/config/SpiderMan2Xbox/save/`,
up to date a few seconds after each save: if `save/progress` is ever empty at start (say, an update that replaced
the whole folder), the copy is put back by itself. Copy the `save` folder somewhere safe from time to time too.
`cache/` beside it can be deleted at any time. To start over from nothing, start a **New Game** in the game's
save menu, or delete both `save/` and `sdmc:/config/SpiderMan2Xbox/`.
</details>

<details>
<summary><b>Can I build it on Windows without WSL, or on a Mac?</b></summary>

The builder is a Linux shell script, so on Windows it runs in WSL, the free Linux from Microsoft:
`build-windows.cmd` installs it if needed and does the rest ([step by step](docs/INSTALL.md#on-windows)).
devkitPro also runs on macOS, but the builder hasn't been tried there.
</details>

## How it works

The game is the x86 program `default.xbe`, made for the Xbox's Pentium III and its NV2A graphics chip. The port:

1. **Recompiles the game's code ahead of time** with the [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp)
   SDK's `xbe_recomp`: every function becomes C++, compiled for the Switch's ARM CPU with devkitA64.
2. **Rebuilds the Xbox's system around it**: the kernel's 120 functions the game imports, threads and
   timers, files (the disc's or the disc image's), Direct3D 8 with its push buffers and vertex programs,
   DirectSound and the controllers, as native code.
3. **Fits the Xbox's 4 GB address space** into the memory a Switch homebrew program can have, in 256 MB slices.
4. **Draws** the game's Direct3D commands on the Switch's GPU with OpenGL (Mesa's driver, from devkitPro): the
   vertex programs and pixel combiners become GLSL shaders, and the textures are decoded from the game's memory once.
   deko3d, the console's own graphics API, can draw them too (experimental), the shaders compiled on the console by
   [libuam](https://github.com/averne/libuam).

More in [docs/TECHNICAL.md](docs/TECHNICAL.md): the recompiler, the Switch layer, the disc image formats, the
development tools and the source layout.

## Building from source

`build.sh` does everything: it builds the PC tools, recompiles your `default.xbe` and builds the `.nro` with
[devkitPro](https://devkitpro.org/wiki/Getting_Started)'s `switch-dev` tools, `deko3d`, `switch-mesa` (OpenGL) and
[libuam](https://github.com/averne/libuam), which it builds the first time:

```sh
bash build.sh --copy-game "/path/to/your/Spider-Man 2.iso"     # or the game's folder, or default.xbe
```

On Windows, `build-windows.cmd` runs the same builder in WSL.

The result is `build-switch/SpiderMan2Xbox.nro`, laid out for the SD card in `out/sd/`.
[docs/BUILDING.md](docs/BUILDING.md) has the details, the tools used for development, the tests, and
how a release is made.

## Support

If you enjoy this port, you can support my work on Ko-fi. It helps me keep updating my ports and make new ones!

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/S4I32A0WMU)

## Credits

Standing on the shoulders of others:

- **Treyarch** and **Activision**, who made the game. Please support the original.
- [**Xbox XBE Recomp**](https://github.com/TGP482/XboxXBE-Recomp) by TGP482: the recompiler and the Xbox runtime
  this port is built on (in `sdk/`, with the changes listed in [docs/TECHNICAL.md](docs/TECHNICAL.md)).
- [**Zydis**](https://github.com/zyantific/zydis) (x86 decoding) and [**toml++**](https://github.com/marzer/tomlplusplus),
  used by the recompiler.
- [**XbSymbolDatabase**](https://github.com/Cxbx-Reloaded/XbSymbolDatabase), [**Cxbx-Reloaded**](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded)
  and [**xemu**](https://github.com/xemu-project/xemu): finding the XDK's functions, and the reference for how the
  Xbox and its GPU behave.
- [**libnx**](https://github.com/switchbrew/libnx) and the switchbrew community, [**devkitPro**](https://devkitpro.org)
  (devkitA64, switch-tools, and the Switch port of [**Mesa**](https://mesa3d.org), the OpenGL backup) and
  [**Atmosphère**](https://github.com/Atmosphere-NX/Atmosphere).
- [**deko3d**](https://github.com/devkitPro/deko3d) by fincs, the Switch's graphics API the port draws with, and
  [**libuam**](https://github.com/averne/libuam) by averne, deko3d's shader compiler as a library, which compiles
  the port's shaders on the console.
- [**sys-clk**](https://github.com/retronx-team/sys-clk): the clock rates of the Switch's performance configurations,
  which the debug menu's clock settings keep to.
- The disc image formats: [**extract-xiso**](https://github.com/XboxDev/extract-xiso),
  [**Repackinator** and XboxToolkit](https://github.com/Team-Resurgent/Repackinator) by Team Resurgent (CCI), and
  [**ciso**](https://github.com/antangelo/ciso) by antangelo (CSO), whose formats the port reads; LZ4 by Yann Collet.

Full list with licenses: [THIRD_PARTY.md](THIRD_PARTY.md).

## License

The port's own code (`switch/`, `gl/`, `src/`, `tools/`, `config/`, `build.sh`) is under the [MIT License](LICENSE). The
SDK in `sdk/` keeps its own MIT license ([sdk/LICENSE](sdk/LICENSE)), and the other third-party code its own
([THIRD_PARTY.md](THIRD_PARTY.md)). The game is not included and is not covered by these licenses in any way.

## Disclaimer

This is an unofficial fan project. It is not affiliated with, endorsed or sponsored by Activision, Treyarch,
Marvel, Sony Pictures, Microsoft or Nintendo. *Spider-Man* is a trademark of Marvel; Xbox is a trademark of
Microsoft; Nintendo Switch is a trademark of Nintendo. No game code or data is distributed here in a usable form:
the releases' `.nro` is encrypted and only opens with your own copy of the game, and what you unlock or build with
it is for you only.

Running homebrew requires custom firmware, which is against Nintendo's terms of service and can get a console
banned from online services; that decision is yours. The software is provided as is, without warranty (see
[LICENSE](LICENSE)).

---

<div align="center">

A project by **SantiBros** · If you like it, star the repo ⭐ and share it

</div>
