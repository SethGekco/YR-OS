YR OS
=====

YR OS is an attempt at a carbon copy of the program of Command & Conquer:
Red Alert 2 - Yuri's Revenge (gamemd.exe, version 1.001), rebuilt as
open source C++. It has no fixes and no optimizations: it is meant to play
exactly like the original, its bugs included. It plays, but not every part
has been checked against the original yet. If something plays differently
from the original, that is a bug in YR OS: please report it.

Source code, plugin guide and bug reports:
https://github.com/SethGekco/YR-OS

You need your own copy of Red Alert 2 with Yuri's Revenge, version 1.001.
None of the game's files are in this download. YR OS uses your copy's
archives, maps, sounds and art, and copies the original program's dialogs,
icons and text from your gamemd.exe when you set it up. It never changes
your files.

Files YR OS reads from your game folder:

  Required:          ra2md.mix, langmd.mix, ra2.mix, language.mix,
                     multi.mix, multimd.mix, blowfish.dll
  Setup only:        gamemd.exe (yros-setup copies its dialogs, icons
                     and text; YR OS never runs it)
  Campaign maps:     maps01.mix, maps02.mix, mapsmd03.mix
  Music:             thememd.mix (or theme.mix without it)
  Movies:            movmd03.mix, movies01.mix, movies02.mix, and
                     binkw32.dll to play them (optional)
  When present:      expandmd01.mix (the 1.001 patch), a mod's other
                     expandmdNN.mix, ecacheNN.mix and elocalNN.mix,
                     a loose ra2md.csf, and loose mod files (.ini,
                     .shp, .vxl ...), all read as the original does
  The disc:          the YR1 disc, or the stand-in (below)

The game writes ra2md.ini (settings), keyboardmd.ini, saved games and
screenshots into the same folder, as the original does.


What has been tested
--------------------

Every function of the original program is rewritten and has a test, and
whole AI skirmishes play out exactly like the original's. But YR OS has
only ever run under Wine on Linux, never on real Windows, and has been
played by one person, mostly in skirmishes. The plugins are tested one
decision at a time, not side by side with the real extensions. The full
list is in docs/STATUS.md and docs/HUMAN_TESTS.md in the source.


Windows
-------

This build has not been tried on Windows itself yet, only under Wine on
Linux. Reports from Windows are very welcome.

1. Copy openyr.exe and yros-setup.exe into your Yuri's Revenge folder,
   the one with gamemd.exe and ra2md.mix in it. YR1-stand-in-disc.iso
   can stay anywhere.
2. Run yros-setup.exe once. It copies the dialogs, icons and text from
   your gamemd.exe into openyr.exe.
3. The game asks for its disc, as the original does. Put the Yuri's
   Revenge disc in, or mount a disc image: right-click the image, then
   Mount. If you have no disc (EA's digital releases come without one),
   mount YR1-stand-in-disc.iso from this download. It is only a stand-in:
   an empty disc labelled YR1, holding none of the disc's contents.
   Windows forgets a mounted image when it restarts: mount it again then.
4. Start openyr.exe.

If the picture is wrong or slow, the same DirectDraw fixes people use for
the original game apply to YR OS too.


Linux
-----

You need Wine (version 9 or newer).

1. Unpack this folder anywhere.
2. Run:  ./play-yros.sh "/path/to/your/Yuri's Revenge folder"
   That folder is the one with gamemd.exe and ra2md.mix in it. Next time,
   ./play-yros.sh is enough: the folder is remembered.

play-yros.sh copies openyr.exe into your game folder and sets it up, makes
a Wine prefix of its own (~/.local/share/yr-os/wine) with a stand-in for
the game's disc, and starts the game in a Wine window the size of your
screen. YROS_DESKTOP=1280x1024 ./play-yros.sh picks another size.


Plugins
-------

PLUGINS.txt, next to this file, is the full guide: what plugins are,
where they come from (they are all inside openyr.exe already), how to
turn them on and which ones a mod needs.

YR OS has plugins that reproduce the INI tags of RockPatch, NPatch, Ares
and Phobos. They are off unless a game folder turns them on, with a text
file named openyr-libraries.ini next to openyr.exe:

    [Libraries]
    1=Gamma12
    2=Delta4

  Alpha1 to Alpha8     RockPatch 1.00 to 1.10
  Beta1 to Beta3       NPatch 1.00, SE and AE
  Beta4, Beta5         NPatch Extended, on SE and on AE
  Beta6                NPSE 2.0
  Gamma1 to Gamma12    Ares 0.1 to 3.0p1 (Gamma12A: Antares)
  Delta1 to Delta5     Phobos 0.1 to 0.4.0.2
  Delta6               Phobos 0.5 (unfinished)
  LiveRules            YR OS's own: reloads the mod's rules while you play
  Performance          YR OS's own: 21 game speeds (skirmish and campaign),
                       an OpenGL renderer, archives kept in memory, a glow
                       on laser beams and picture effects (below)

Ares.dll, Phobos.dll and Syringe do not work with YR OS: these plugins
take their place. Making a plugin of your own is docs/PLUGINS.md in the
source.


Performance settings
--------------------

With Performance turned on, these go in RA2MD.INI in your game folder,
under [Performance] (a full screen game; -WIN keeps DirectDraw):

    [Performance]
    SpeedLevel=12         ; 1 to 21 (also on the speed slider)
    Renderer=OpenGL       ; the graphics card shows the picture
    LaserGlow=40          ; a glow around laser beams, 1 to 100
    Effects=Vibrance:40, Sharpen:30, Bloom:25, FXAA:50
    WorldEffects=60       ; smoke, dust, sparks, weather, ... 1 to 100
    Weather=Auto          ; None, Auto, Rain, Snow, Hail or Storm
    UnitLimit=4096        ; units selected and ordered at once, 500 to 8192

UnitLimit= raises the original's limits on how many units can be
selected at once (500 on screen), how many orders one frame sends (128;
with more units selected the rest did not move) and how many a frame
carries out (256), in skirmish and campaign games. 0 keeps the
original's; online games always keep them.

Effects are run by the graphics card on the finished picture, in the
order written; each may have a strength from 0 to 100 after a colon.
Built in: Sharpen, Vibrance, Contrast, Bloom, FXAA, Scanlines, Vignette.
Any other name is a shader of your own, Shaders\<name>.glsl in the game
folder; the Shaders folder here holds an example (Effects=Sepia:60 once
it is copied there). Each start writes openyr-effects.log in the game
folder: what ran, and why an effect did not. The plugin guide's
"Effects of your own" explains how to write one.

World effects (OpenGL renderer) add engine exhaust, rocket flames and
vapour trails, heat haze, smoke, dust, debris, softer particles, leaves
in the wind, rain, snow, hail, cloud shadows and sun rays. WorldEffects=
turns them all on; each has its own key too (Exhaust=, Steam=,
HeatHaze=, Smoke=, Dust=, Debris=, Particles=, Leaves=, Clouds=,
SunRays=), and Wind= and WindDirection= steer the wind. They change only
the picture, never the game, so online games stay in step; the plugin
guide's "World effects" lists them all. The OpenGL renderer and
the effects have been run under Wine only, not yet on Windows or on a
real graphics card.


What does not work
------------------

- Online play through CnCNet: its client adds DLLs to the game, and YR OS
  cannot load DLLs (Ares, Phobos and other Syringe extensions included;
  use the plugins above instead).
- Saved games made with plugins in use lose the plugins' own state when
  loaded.


License
-------

YR OS is free software under the GNU General Public License, version 3 or
later (LICENSE). You may use, change and share it; if you share a changed
version, you must share its source under the same license.

YR OS is not made, endorsed or supported by Electronic Arts. Command &
Conquer, Red Alert 2 and Yuri's Revenge are trademarks of Electronic Arts,
which owns the game and its files.
