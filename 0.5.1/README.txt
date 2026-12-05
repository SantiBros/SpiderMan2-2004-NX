Spider-Man 2 (Xbox) for Nintendo Switch
=======================================
by SantiBros

The original Xbox game, recompiled for the Switch. It is playable: it has been
played on a Switch Lite in handheld mode, smoothly and with its music, sound
effects and voices.

  - The picture is drawn by the Switch's graphics chip, every frame, with
    OpenGL (deko3d, the Switch's own graphics API, is an experimental choice).
    The debug menu's counter (ZL + ZR + -) shows the frame rate.
  - New in 0.5.1: the game's button icons show the Switch's buttons (by
    position its A shows B, the triggers ZL and ZR, Start and Back + and -);
    on the pause screen, - opens a page with every control; the Recommended
    overclock is a medium one (CPU 1581 MHz, GPU 614.4 MHz).
  - New in 0.5.0: photo mode (- and L3), the HUD hidden or shown (- and R3),
    54 achievements with their own icons, and a menu before the game starts
    (drawn with the game's own art): Original Mode or Remaster Mode, your
    game file, the graphics API, the overclock and the other settings, with a
    preview of the screen and the HUD. Also HUD styles, 16:9 letterboxed in
    4:3 for 4:3 TVs, four new 4:3 sides, save states in the debug menu, and
    the port's menus in English, Spanish, French, German, Italian and
    Portuguese.
  - Sound goes through the Switch speaker/headphones.
  - Not confirmed on a console yet: playing docked on a TV. Saved games
    didn't load before 0.2.3; they do now.
  - Updating: get the new SpiderMan2Xbox-SD.zip from the installer page (or
    build the new version) and copy its switch folder over this one. Your
    game/ and save/ folders stay as they are.
  - This .nro was made with YOUR copy of the game (unlocked with it on the
    installer page, or built from it on a computer). It contains code derived
    from the game, so keep it to yourself: do not share it.


1. Put your copy of the game on the SD card
-------------------------------------------

Into sdmc:/switch/SpiderMan2Xbox/game/ put ONE of these:

  a) A disc image of your game, any of:
       .iso / .xiso   an XISO (game partition only) or a full disc dump
       .cci           compressed, as Repackinator makes for Cerbios
       .cso           compressed, as Repackinator or ciso make (version 2)
     Split images work too: name.1.iso, name.2.iso, ... (or .1.cci, .1.cso):
     put ALL the parts in the folder. Split images are what a FAT32 card
     needs, as it cannot hold a file over 4 GB.

       game/
         Spider-Man 2.iso                 (any name)

  b) The files from your disc:

       game/
         default.xbe
         data/
           game.ini
           movies/
           packs/
           sound/

Not read: .zip, .7z or .rar archives (extract the image or the folder from
them first), Xbox 360 images, and the old zlib CSO (version 1) made for the
PSP.

It must be the game code the .nro was made with: the US edition's, or another
edition built from the same code; or the European French, German and Spanish
edition, which the port makes into the US one with its patch (from 0.4.1). The
log names your copy's game code and regions. With another release the screen
says so and asks before starting, as it would most likely crash.


2. Start it with full memory
----------------------------

Open the Homebrew Menu by HOLDING R while you start any game (not from the
Album: the Album gives homebrew too little memory). Then start
"Spider-Man 2 (Xbox)".

Until the game draws its first picture, the screen says "Loading...". With
the debug menu's "Start-up log" on, it shows the newest lines of the log
instead, so a photo of it tells how far the game got.

The game is in the console's language: English, Spanish, French, German or
Italian menus and subtitles (any other language: English), from any edition.
The voices come from your copy: the US disc has English ones, the European
discs French, German and Spanish, or Italian. The debug menu's Voices picks
them apart from the text.

Hold while you start it (until the blue screen appears), for that start only,
to find where a problem comes from:

  L    sound off
  ZL   OpenGL when deko3d is chosen (if the picture looks wrong with
       deko3d: then set Renderer back to OpenGL)
  R    the old CPU renderer: a still picture every few seconds, without the
       graphics chip
  ZR   the graphics chip fed from the game's own thread (no render thread)

Your saves are in save/ beside the .nro: save/progress/ holds the game's
saves, save/data/ what the game keeps for itself. Back up the save folder
from time to time; updates don't touch it. A copy is also kept in
sdmc:/config/SpiderMan2Xbox/save/ and put back by itself if save/progress
is ever empty at start (to start over, delete both, or choose New Game in
the game's save menu). cache/ holds the rest of the Xbox's
hard disk and the shader list, and can be deleted at any time. A version
before 0.1.0 kept everything in hdd/: its saves are moved to save/ at the
first start.


3. Controls
-----------

The game shows Xbox buttons. By default they are mapped by position, as on
the Xbox's controller:

  Xbox A (bottom)  = Switch B        Xbox B (right) = Switch A
  Xbox X (left)    = Switch Y        Xbox Y (top)   = Switch X
  Start = +    Back = -    triggers = ZL / ZR    white / black = L / R
  sticks and D-pad as on the Xbox

The debug menu's Buttons setting maps them by letter instead (Switch
layout): A is A, B is B, X is X and Y is Y.

Hold - and press R3 (click the right stick) to hide or show the HUD. Hold -
and press L3 for photo mode. A quick press of - alone still reaches the game.

Hold + and - together for one second to quit.


Before the game starts
----------------------

At every start, once the game is found, a menu drawn with the game's own art
(read from your copy) asks how to play:

  Original Mode   the game exactly as it was released on the Xbox: 480p,
                  4:3 with black sides, the HUD always shown; no photo mode,
                  HUD button or achievements. Your Remaster settings are
                  kept for next time.
  Remaster Mode   everything the port adds: photo mode, the HUD button,
                  achievements, 720p or 1080p, 16:9, the 4:3 sides, the CRT
                  filter, sharper upscaling, texture filtering, voices.
                  Each one can be turned off on its own on the Remaster
                  page.

Up/Down picks one, the game's A (the bottom button with the Xbox layout) or +
starts it, the game's Y opens the settings: L/R (or ZL/ZR) go through the
pages (Game file, Remaster, Graphics, Screen & HUD, Performance,
Achievements, Options), Left/Right change a setting, B goes back. Game file
lists every copy found with its format (folder, ISO, XISO, CCI, CSO);
Remaster turns each of Remaster Mode's functions on or off (off, it is as
in Original Mode: photo mode off, - and L3 do nothing; the HUD button off,
the HUD is always shown; achievements off, none unlock); Graphics has the
graphics API (OpenGL, or deko3d, experimental); Screen & HUD has the
screen, 16:9 in 4:3, the CRT filter and the HUD's style, with a preview;
Performance has the overclock: Off (the console's own clocks, the default),
Recommended or Custom. They are the debug menu's settings, in the same
settings.ini.


Photo mode
----------

Hold - and press L3 while you play (not in menus, cutscenes or loading): the
game stops, the HUD hides and a free camera takes over.

  left stick       move the camera        right stick   look around
  ZL / ZR          down / up              L / R         zoom out / in
  D-pad left/right the filter: none, black and white, sepia, comic,
                   vintage, noir, vivid
  D-pad up         hide or show the bar of controls
  R3               the camera back where it started
  +  (or - + L3)   back to the game
  Capture button   saves the picture in the console's album

The camera stays within about 20 metres of where photo mode opened.


Achievements
------------

The game's 40 awards and 14 of the port's own (1,000 web swings, a 20-hit
combo, photo mode and its filters...), each with its own icon. A notice shows
each one as it unlocks; the debug menu's Achievements row lists them all. They
are kept in sdmc:/config/SpiderMan2Xbox/achievements.txt, for every save on
the console.


4. Debug menu
-------------

Hold ZL + ZR and press - (in any order) to open the port's settings; the
same, B or + close it. Up/Down picks a setting, Left/Right or A changes it
(the touch screen works too). The game gets no input while it is open. Its
first row shows the mode; in Original Mode the Remaster settings (voices and
the picture) are shown but not changed. The list scrolls when it doesn't fit.

  Menu language       Auto, English, Espanol, Francais, Deutsch, Italiano,
                      Portugues: this menu's and the menu before the game's
                      language, at once
  Language            Auto (the console's), English, Espanol, Francais,
                      Deutsch, Italiano: menus and subtitles - from the next
                      start
  Voices              Auto (the text's language if your copy has those
                      voices, else your copy's own), or any language your
                      copy has voices in - from the next start
  Resolution          480p (the Xbox's), 720p, 1080p (docked; 720p in
                      handheld mode) - the whole picture and the movies;
                      more work for the GPU
  Screen              4:3 with black, blurred, web or suit sides (the web in
                      the suit's red, blue and black), on a 2000s or a
                      70s CRT TV, or 16:9: the wide view (the game's own
                      wide camera, more city at the sides; the HUD and menus
                      stay 4:3) or the close view (Spider-Man and the city a
                      third bigger, the HUD and menus a tenth bigger); in
                      both, the letterboxed cutscenes fill the width. New:
                      4:3 between comic book pages, the city at night,
                      newspaper pages or a frame in the game's interface
  16:9 in 4:3         off, wide view, close view: for a 4:3 TV, the 16:9
                      picture letterboxed in the 4:3 one (as the Xbox's own
                      Letterbox setting), with any 4:3 Screen
  Upscaling           smooth or sharp
  CRT filter          off, light, strong (scanlines, the screen's colour
                      stripes and glow, as on an old TV; strong also curves
                      the glass)
  Texture filtering   standard, anisotropic 4x, 8x, 16x (much more work for
                      the GPU in the city)
  Vibration           off, low, medium, high (Joy-Con or a Pro Controller;
                      the Switch Lite has none of its own)
  Buttons             Xbox layout (by position, the default) or Switch
                      layout (by letter: A is A, B is B...)
  HUD                 shown or hidden (- and R3 change it while you play)
  HUD style           Original, 2002 Game, 2002 Style, 2004 PSP, 2004 PSP
                      Style, E3, HD, HD alternative colour: the HUD in the
                      looks of the HUD packs made for the game, made from
                      your copy's own HUD
  CPU / GPU / memory  stock (the default: the console's own, no overclock),
  clock               auto (1581 MHz CPU, 614.4 MHz GPU, 768 docked, the
                      console's memory clock), or rates Nintendo's own profiles use (up to
                      1785 / 768 / 1600 MHz); the console's own clocks come
                      back in the HOME menu and when you quit
  Frame-rate counter  off, FPS, full (top left)
  Sound volume        100% to 25%, off
  Renderer            OpenGL (the default), deko3d or CPU - from the next
                      start; if a start on deko3d stops in its first
                      minute, the next uses OpenGL until deko3d is chosen
                      again
  Render thread       on or off - from the next start
  Start-up log        the log on the start screen - from the next start
  State slot          1 to 5, with the day it was saved
  Save state          A keeps where Spider-Man stands, his facing and the
                      camera in that slot (states/ beside the .nro; never in
                      the game's saves). Only while you play
  Load state          A puts him back there (in the chapter it was saved in)
  Achievements        A shows the list: Up/Down scroll, B back
  Update              A asks GitHub for the newest version; a newer one is
                      downloaded from its release, unlocked on the console
                      with your game's default.xbe and put in place of this
                      .nro (the old one kept as SpiderMan2Xbox.nro.old), then
                      A again starts it. Needs the internet; your saves and
                      settings stay.

The settings are kept in settings.ini beside the .nro: delete it to go back
to the recommended ones. If the game runs under 30 frames a second in busy
places, choose an overclock (Recommended, or the clocks on Auto), then try a
lower resolution.



5. What to send back
--------------------

The whole sdmc:/switch/SpiderMan2Xbox/logs/ folder (the newest sm2_NNN.log
and crash.txt if there is one), plus a photo of the screen if something looks
wrong or it stops. Every 5 seconds the log has a "perf:" line that says how
fast it runs and where the time goes, and a "hitch:" line marks each stutter.
cache/shaders.cache keeps the shaders the game needed, so the next start
builds them before you need them (cache/deko3d.cache keeps them compiled for
deko3d): leave them there (a new version of the port
keeps it, and brings it up to date by itself). If the console had to be restarted, also send the newest
files in sdmc:/atmosphere/crash_reports/ and sdmc:/atmosphere/fatal_reports/
if they are from that time.


Support
-------

The port is free. If you enjoy it, you can support its development at
https://ko-fi.com/santibros
