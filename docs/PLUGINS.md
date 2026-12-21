# Making your own plugin

YR OS's plugins are called *libraries* in the code (`src/library/`). A
library adds to the game what a community extension added: its INI tags
and its changes to how the game behaves. YR OS comes with libraries for
RockPatch, NPatch, Ares and Phobos, written from those projects' public
documentation, never from their code. `docs/LIBRARIES.md` lists what each
one covers, row by row, and what is still open.

This guide has four parts:

0. How plugins work, in short.
1. Turning on the libraries YR OS already has. That needs no code.
2. Making a library of your own, with a worked example you can copy.
3. What is hard about it today, so you know before you start.

## 0. How plugins work

- **A plugin is code built into the game.** Each one is a few C++ files
  in `src/library/`, compiled into `openyr.exe` with the rest of the
  game. YR OS does not load plugin DLLs, and it cannot load Syringe
  extension DLLs (Ares, Phobos and the like): those patch the original
  program's machine code, which YR OS does not have.
- **Off unless chosen.** A game folder chooses plugins when the game
  starts (part 1). With none chosen, nothing below runs and the game is
  the original.
- **Extension points.** Where a plugin changes the game, the game's
  function has a block `if constexpr (Library::Points) { ... }` next to
  the original's code, marked with a `// LIBRARY` comment. Inside it, the
  plugin is asked whether it is chosen and what to do. The original's
  path around it is never changed, so the game with no plugin is the
  carbon copy.
- **Reading the mod's INI files.** Each time the game reads a section of
  `rulesmd.ini`, `artmd.ini`, a map or a game mode (the general section,
  a unit, a weapon, a warhead, an animation and so on), each chosen
  plugin then reads its own keys from the same section.
- **Plugins keep their own tables.** A plugin never adds fields to the
  game's classes, whose layouts are the original's. It keeps what it read
  in tables keyed by the type (`std::unordered_map`), and its state of
  each object in tables keyed by the object.
- **Families and series.** Plugins that reproduce one extension form a
  family (Alpha is RockPatch, Beta NPatch, Gamma Ares, Delta Phobos), and
  each family has one plugin per *series*: a run of the extension's
  releases in which no tag changed meaning. Only one series of a family
  is on at a time. Families combine, as mods stack Ares and Phobos.
- **Saved games.** A plugin's own tables are not written into saved
  games yet. Loading a game saved with a plugin's feature in use loses
  that feature's state.
- **Multiplayer.** Every player needs the same plugins and the same mod,
  as with extensions. Nothing checks that yet.

## 1. Turning on a library (no code)

With no library chosen, YR OS is the original game: none of the code
below runs. A game folder chooses libraries in either of two ways:

- **A file named `openyr-libraries.ini`** in the game folder:

  ```ini
  [Libraries]
  1=Gamma12
  2=Delta4
  ```

- **`-LIBRARY=<name>`** on the command line, once per library, in order:
  `openyr.exe -LIBRARY=Gamma12 -LIBRARY=Delta4`.

The names, and how complete each is (`docs/STATUS.md` has the counts,
`docs/LIBRARIES.md` every change):

| Name | Reproduces | State |
|---|---|---|
| `Alpha1` to `Alpha8` | RockPatch, from 1.00 to 1.10 | every documented change built but one |
| `Beta1` to `Beta3` | NPatch 1.00, SE and AE | every documented change built |
| `Beta4`, `Beta5` | NPatch Extended (NPExt) on SE #0022 and on AE #0011 | 104 of its 124 changes built (5 of them in part); the other 20 are not built, each with its reason |
| `Beta6` | NPSE 2.0 (#208), from the three parts of its manual found | 28 of 31 changes built (7 in part), 3 not built |
| `Gamma1` to `Gamma12`, `Gamma12A` | Ares, from 0.1 to 3.0p1 (`Gamma12A`: 3.0p1 as Antares rebuilds it) | all but 5 changes built |
| `Delta1` to `Delta5` | Phobos, from 0.1 to 0.4.0.2 | all but 34 changes built |
| `Delta6` | Phobos 0.5 (by its release branch until its stable) | in progress: 115 of about 510 changes |
| `LiveRules` | YR OS's own: change the mod while playing (below) | built |
| `Performance` | YR OS's own, from Udo's Revenge: 21 game speeds, paced drawing (below) | built |

None has been compared side by side with the real extension in a game
yet. Each change has a test of the decision it makes; how it looks,
sounds or plays in a game is for players to check
(`docs/HUMAN_CHECKS_ROWS.md`). Please report anything that plays
differently from the real extension.

`src/library/library.h` gives the exact releases each name covers.

### LiveRules: modding while playing

`LiveRules` is YR OS's own plugin, after the idea of the old YR Dynamic
Patcher: edit the mod while a game runs and see the change at once. With
it chosen (`1=LiveRules` beside any other libraries), a skirmish or
campaign game reads its rules again:

- when you save `rulesmd.ini` (or the `RULEMD*.INI` file the game
  started with), `artmd.ini` or the live file `openyr-live.ini` in the
  game folder: the game looks about once a second and reloads half a
  second after the file stops changing;
- at the first frame of a game, when there is a live file;
- when you press the **Reload rules** key (Options, Keyboard, Interface;
  it has no key until you give it one).

A message in the game says when it reloaded and names what changed, for
example `LiveRules: rules reloaded, 1 change: [MTNK] Speed=10`; the debug
log lists every change.

**The live file.** `openyr-live.ini` is yours: put in it only the values
you are trying out, and they are read last, over the mod's rules and the
map. Delete it (or a line of it) and the next reload goes back to the
mod's own values for the keys the mod sets; a key the mod leaves out keeps
the live file's value until you quit and start YR OS again (nothing reads
a key that is not there, and the message says "removed (value kept)").
For example:

```ini
[MTNK]
Speed=10
Strength=500

[105mm]
Damage=90
```

**Health.** When a type's `Strength=` changes, its units keep their share
of it: a tank at half health stays at half. To keep the points as they
are instead (no more than the new strength), add `KeepHealthShare=no`
under `[LiveRules]` in the live file.

**A new game.** At the first frame of a game (a saved one too) the live
file, when there is one, is read and its values named.

**What a reload reads.** It replays what the game read when the scenario
started, in the same order: the rules file (with Ares's `[#include]` files when an
Ares series is chosen), `LANGRULE.INI`, the game mode's file, a campaign
mission's own INI, the map, and `TMCJ4F.INI` where skirmish reads it, then
the live file. So a map's own values still win over the rules file, as
they do at the start, and the live file wins over both.

Every type the files name is read again, so units, weapons and warheads
already on the map use the new values right away (a tank fires its
weapon's new `Damage=` on its next shot), and a new section makes a new
type. Not read again: `aimd.ini` (AI teams and triggers), theaters,
sounds and music, and what an object copied from its type when it was
made: a house keeps its country's bonuses. Network games never reload,
since every player must run the same rules.

Each family (a Greek letter) has one series at a time: choosing `Gamma11`
and then `Gamma12` keeps only `Gamma12`. Phobos (`Delta`) is a family of
its own, so it can be chosen beside an Ares series, as mods often stack
the two. When two libraries change the same thing, the one listed later
wins.

### Performance: more game speeds

`Performance` is YR OS's own plugin, from Udo's Revenge's speed code.
With it chosen (`1=Performance` beside any other libraries), a skirmish
or campaign game:

- has **21 speeds** instead of 7, on the speed slider in the options
  (Game Controls) and in the skirmish setup. Speeds 1 to 20 run 4, 6, 8,
  10, 12, 15, 20, 24, 30, 40, 45, 60, 75, 90, 120, 150, 200, 300, 450 and
  600 game ticks a second; speed 21 ("21 MAX") runs as fast as the
  machine can. The original's seven speeds are 4, 5, 6, 7, 9, 12 and 21.
  The slider is there in a campaign too, even where the original hides
  it.
- paces its ticks on a precise clock (sleeping, then yielding the last
  1.5 ms) instead of the original's 60-a-second timer, which cannot run
  faster than 60 ticks a second.
- draws the map at most 120 times a second when the ticks come faster,
  and at most 60 once 1,500 objects or more are in play, so a fast speed
  spends its time on the game, not on drawing. The mouse, the keys and
  the interface still answer every tick; a key or the end of a band box
  draws at once.
- clears the screen's 16-bit rectangles with SSE2 or AVX2 instructions
  where the processor has them (the same pixels, faster).

Animations take the same number of ticks at every speed (the original's
30-a-second steps), so at speed 15 everything, animations included, runs
four times as fast as at speed 9. The original instead gives animations
fewer ticks at its faster speeds, so with this plugin a game does not
play out tick for tick like the original at the same speed.

How much faster: in a no-input AI skirmish under Wine on one machine,
YR OS without the plugin, at the original's fastest speed (no wait), ran
roughly 240 to 370 ticks a second; with this plugin at speed 21 the same skirmish ran over 1,300 a
second, most of the gain from drawing the map 120 times a second instead
of every tick. Your machine and map will differ.

Network games keep the original's speeds and timer: every player must
run the same ticks. The settings are written to `RA2MD.INI` with the
game's options:

```ini
[Performance]
SpeedLevel=9      ; 1 to 21
RenderFPS=120     ; the draw cap; 0: none, else 30 to 1000
BusyRenderFPS=60  ; the cap with 1,500 objects or more; 0: none
```

**The OpenGL renderer.** With `Renderer=OpenGL` in `[Performance]` of
`RA2MD.INI`, a full screen game draws without DirectDraw: the game's
surfaces are the plugin's own memory surfaces, and a thread of its own
shows the screen's picture with OpenGL (through the graphics card)
whenever it changes, in a window of its own over the game's, the menus
and dialogs included. The mouse goes through it to the game. Windows 8
and later run DirectDraw in software, slowly and with flicker in some
setups; this takes DirectDraw out of the way. With `-WIN` (a window) the
game keeps DirectDraw.

**Helper threads.** `Threads=` sets how many threads share large copies
and fills of the renderer's surfaces (0, the default: one fewer than the
processor's cores, at most 16 threads in all; 1: none). With DirectDraw
they have nothing to do: its driver makes those copies.

```ini
[Performance]
Renderer=OpenGL   ; or DirectDraw (the default)
VSync=yes         ; wait for the display's refresh
Threads=0         ; 0: the cores less one; 1: none; else that many
```

What they are not: the game's own drawing (units, buildings, the map)
and its logic still run one tick after another on one processor core;
the graphics card shows the finished picture. Under Wine with software
OpenGL the same game ran at the same speed with either renderer (drawing
is capped at 120 pictures a second, a small part of the time); on
Windows with a graphics card it has not been measured. When the display
cannot take the game's size, the picture sits at the top left at its own
size: scaling it is not built. The game's menus are real Windows dialogs
under the picture, so a scaled picture would put every click in the wrong
place.

**Large games.** With thousands of units the time goes to the game's
logic, not to drawing: in a big battle mostly to path finding (routes
for every moving unit), the rest to targeting and the units' own
updates. The game draws once a tick, so in such a game the draw rate is
the tick rate. That logic runs on one core in every build, as in the
original. Every machine in a network game, and a replay, must make the
same moves in the same order, and spreading them over cores would change
the order. What YR OS does instead, with or without this plugin, is make
that core's work cheaper. The downloads are built optimized, and the
original's exact arithmetic costs a fraction of what it did. In an
8-player skirmish with 3,600 extra units hunting each other, under Wine
on one machine, the first 400 ticks took 30 seconds, against 87 with
the 2026.12.20 download. The game plays out the same: in
`tools/lockstep.sh` an 8-player skirmish keeps the original's game state
in every tick.

Memory: YR OS is a 32-bit program, large-address-aware like the
original, so it can use up to 4 GB on 64-bit Windows and under Wine
(2 GB on 32-bit Windows). That 3,600-unit game used about 1 GB, two
thirds of it the archives kept in memory (`PreloadArchives=`). More
than 8 players and maps larger than 512 by 512 cells are limits of the
game's own formats (maps, saves, the network protocol), not of memory or
the processor. [docs/LIMITS.md](LIMITS.md) lists them for engines that
change the formats; this plugin does not.

**More units at once.** The original game has three limits that bite
in big battles, and in a skirmish or campaign this plugin raises all
three to `UnitLimit=` (4,096 by default; at most 8,192; 0 keeps the
original's):

- **Selecting.** Only the first 500 objects drawn on screen can be
  picked, by a band box, a type selection or a click. The map is drawn
  top to bottom, so with more on screen the lower part could not be
  selected.
- **Giving orders.** One frame sends at most 128 orders, and the rest
  are dropped without a word: with 300 units selected, a move order
  reached only the first 128 (the ones highest on screen), and the
  others stayed put. With the plugin a full order queue is handed on at
  once (the game's own event list holds 16,384), so every selected unit
  gets the order.
- **Carrying them out.** A player's move and attack orders are carried
  out at most 256 a frame, the rest dropped. With the plugin up to
  `UnitLimit=` are, and they still move as one group, each unit
  given its own cell around the destination.

The engine has no other limit on how many units move or follow orders
at the same time. A very large group takes longer to sort into its
cells in the frame the order arrives (each unit is compared with the
others).

Network games keep the original's 500, 128 and 256: every player's
computer must carry out the same orders, and a player on the original
game would drop what this one keeps.

```ini
[Performance]
UnitLimit=4096    ; 500 to 8192; 0: the original's limits
```

**Archives in memory.** `PreloadArchives=` is how many megabytes of the
game's archives (its `.mix` files) the plugin reads into memory as the
game opens them, so that what the game reads later comes from memory,
not the disk (1024, the default; 0: none; at most 3072). An archive
inside another costs nothing more. Movie archives (`MOVIES*.MIX`,
`MOVMD*.MIX`) stay on disk, and so does an archive that does not fit in
what is left. The memory is kept until the game ends. A stock install
reads about 690 MB at start (`RA2.MIX`, `RA2MD.MIX`, the language and
music archives, the multiplayer maps). It works with either renderer.
YR OS is a 32-bit program: if a large mod runs short of memory, lower it
or set 0.

**Laser glow.** With the OpenGL renderer, `LaserGlow=` (1, faint, to
100, strong; 0, the default, for none) has the graphics card add a glow
around the game's laser beams (weapons with `IsLaser=yes`, and
house-coloured beams), in each beam's colour and as bright as the beam
(a fading beam's glow fades with it). The beams themselves are drawn
exactly as before; the glow is added over the battlefield, over a
building that stands in front of a beam too, never over the sidebar.

```ini
[Performance]
PreloadArchives=1024  ; MB of archives kept in memory; 0: none
LaserGlow=40          ; 1 to 100; 0: none (OpenGL only)
```

**Effects.** With the OpenGL renderer, `Effects=` has the graphics card
run picture effects each time the screen is shown. List them in the
order they should run, separated by commas. Each can have a strength
from 0 to 100 after a colon; without one it is 50. Built in:

| Effect | What it does |
|---|---|
| `Sharpen` | crisper edges |
| `Vibrance` | dull colours stronger; strong colours and greys nearly as they are |
| `Contrast` | darks darker and lights lighter, along a smooth curve |
| `Bloom` | a soft light around bright things: fires, lights, explosions, beams |
| `FXAA` | jagged edges smoothed (fast approximate anti-aliasing) |
| `Scanlines` | every other row of pixels darker, as on an old screen |
| `Vignette` | the corners darker than the middle |

```ini
[Performance]
Renderer=OpenGL
Effects=Vibrance:40, Sharpen:30, Bloom:25
```

The game's own drawing does not change: the effects work on the
finished picture, menus and sidebar included, at the game's own size. They need OpenGL 2.0 and
framebuffer objects, which every graphics card of the last fifteen years
has. At most 8 run. An effect that cannot run is left out and the
others still run. Each start with `Effects=` set writes
`openyr-effects.log` in the game's folder. It holds the card's OpenGL
version, what runs, and why an effect does not: a misspelt name, a
missing file, or the compiler's message for a shader of your own.

**Effects of your own.** A name in `Effects=` that is not a built-in
effect is a file of yours: `Shaders\<name>.glsl` in the game's folder.
The name may hold only letters, digits, `_` and `-`. The file is the body of a GLSL 1.10
fragment shader (OpenGL 2.0's shading language): a `void main()` that
sets `gl_FragColor`. YR OS puts this before it:

```glsl
#version 110
uniform sampler2D Picture;   // the picture so far (the last effect's)
uniform vec2 PictureSize;    // its size in game pixels, e.g. 1024 x 768
uniform vec2 TextureSize;    // Picture's own size (a power of two, larger)
uniform vec2 OutputSize;     // the pixels this effect makes
uniform float Strength;      // the strength from Effects=, 0.0 to 1.0
uniform float Time;          // seconds since the renderer started
varying vec2 Coord;          // this pixel's place in Picture
vec3 Pixel(vec2 offset);     // the colour `offset` game pixels from here
                             // (y counts down), held to the picture's edge
```

An example, [docs/shaders/Sepia.glsl](shaders/Sepia.glsl), turns the
picture brown like an old photograph. Copy it to `Shaders\Sepia.glsl` and
set `Effects=Sepia:60`:

```glsl
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec3 aged = vec3(dot(here, vec3(0.393, 0.769, 0.189)),
		dot(here, vec3(0.349, 0.686, 0.168)),
		dot(here, vec3(0.272, 0.534, 0.131)));
	gl_FragColor = vec4(mix(here, clamp(aged, 0.0, 1.0), Strength), 1.0);
}
```

At Strength 0 an effect should leave the picture as it is, as the
built-in ones do. The compiler's line numbers in `openyr-effects.log`
are your file's own (source string 1). `Time` moves only when the
picture is shown, which in a game is up to `RenderFPS=` times a second.
The file is read once, when the renderer starts, so after changing it
restart the game. The built-in effects are written the same way
(`src/library/performanceeffects.cpp`), and a modder can start from one
of them. To check a shader without the game, put the prelude above
and your file into one `.frag` file and run `glslangValidator` on it.

**World effects.** With the OpenGL renderer the graphics card can add
to the battlefield what the game does not draw. `WorldEffects=` (0 to
100) turns them all on at that strength; each key below takes its own
strength (0 for off) over it:

| Key | What it adds |
|---|---|
| `Exhaust=` | engine smoke behind driving vehicles; flames and trails behind aircraft, jumpjets and Rocketeers; rocket and missile flames |
| `Steam=` | white vapour trails behind rockets and missiles; spray behind ships and hovercraft on water |
| `HeatHaze=` | shimmering air over flames, engines, thrusters, burning wrecks and explosions |
| `Smoke=` | damaged vehicles and buildings smoke (flames too when red); explosions leave a column of smoke; wrecks burn for a few seconds |
| `Dust=` | dust behind vehicles on bare ground (snow on snow maps, sand on desert ones), under low jumpjets, and from explosions on the ground |
| `Debris=` | a flash, sparks and pieces from every explosion; destroyed vehicles and aircraft burst into pieces |
| `Particles=` | the game's own smoke, gas, fire and spark particles get a soft cloud or a glow around them |
| `Leaves=` | trees shed leaves in the wind (snow from the branches on snow maps) |
| `Clouds=` | cloud shadows drifting over the ground with the wind |
| `SunRays=` | warm shafts of light from the top left, through the gaps between the clouds when there are clouds |

`Weather=` is `None`, `Auto` (snow on a snow map, a storm while a
lightning storm rages; the default with `WorldEffects=`), `Rain`,
`Snow`, `Hail` or `Storm` (heavy rain, strong wind, a darker sky), with
`WeatherStrength=` (0 to 100, 50) for how much. `Wind=` (0 to 100, 30)
is how hard the wind blows and `WindDirection=` its way: `Auto` (it
turns slowly) or degrees clockwise from the top of the screen (90 blows
to the right). Rain, snow, smoke, dust, leaves and the clouds drift with
it. The moon has no wind, weather or leaves.

```ini
[Performance]
Renderer=OpenGL
WorldEffects=60       ; everything at 60
Clouds=0              ; but no cloud shadows
Weather=Rain
WindDirection=90
Effects=Bloom:30      ; flames, flashes and sparks glow
```

Only the picture changes. The effects read where units, projectiles,
trees and explosions are and never change the game; they draw their own
random numbers, never the game's, so every machine plays the same game
and online games stay in step whatever each player has set. Nothing
shows for what you cannot see: under the shroud or the fog, or an enemy
that is cloaked or disguised. Your own cloaked units give nothing off
either. Rain, snow and hail fall only over ground you have explored, and
rain lightens dark ground and darkens light ground so it shows on both. The world effects are drawn into the picture before `Effects=`
run, so `Bloom` makes flames, flashes and sparks glow. Heat haze, cloud
shadows and sun rays need OpenGL 2.0 and framebuffer objects; without
them the smoke, dust, sparks, leaves and weather are drawn over the
picture and the rest is left out. At most 9,000 of the effects' own
particles are alive at once. `openyr-effects.log` lists the settings
and what runs.

Tested: unit tests, and under Wine (software OpenGL): the intro and
menu movies, the menus, starting a skirmish with the mouse, the game's
cursor. Not tested: Windows, a real graphics card, alt-tab, changing the
resolution during a game, a whole game. The archives in memory: unit
tests, and under Wine (690 MB read, the menus and a skirmish); load
times not measured. The laser glow: unit tests (the game's own beams
hand their lines over and draw exactly as without it), and under Wine
with two test lines put in by a test build; no real beam has been seen
glowing in a game yet. The effects: unit tests (`Effects=` read; every
built-in effect and the Sepia example compiled by `glslangValidator`, the
reference GLSL compiler), and under Wine (software OpenGL): five built-in
effects at once, the Sepia example from a `Shaders` folder, and a broken
file, a missing one and a bad name each left out with its reason in the
log, on the menus and the battlefield. Not tested: Windows, a real
graphics card, what the effects cost a frame. The world effects: unit
tests (the settings read; smoke, flames, trails, spray, dust, leaves,
debris and the weather from made-up units, trees and explosions; the
weather kept off unexplored ground; the sprites carried onto the shown
picture, stretched, covered by a menu and timed out; the world pass
compiled by `glslangValidator`), and under Wine (software OpenGL) in an
8-player skirmish on a snow map with `WorldEffects=` 70 to 100: rain
over explored ground only, engine smoke, a force-fired explosion's
flash, sparks, pieces and smoke, cloud shadows; and a 600-second
skirmish with every world effect at 100 in a storm kept the original's
game state in every frame compared (`tools/lockstep.sh`). Not tested:
Windows, a real graphics card, what they cost a frame, snow, hail,
leaves, wakes, aircraft and rockets in a game, a human's game.

## 2. Making a library of your own

### What you need

- **Linux**, or WSL on Windows. YR OS has only ever been built on Linux.
- **A C++20 compiler** for the tests (`g++` 13 or newer; YR OS is built
  with 15).
- **mingw-w64** for the game itself, which is a 32-bit Windows program
  (`i686-w64-mingw32-g++`, 13 here).
- **CMake, ninja and Python 3.**
- **Wine**, to run the Windows build and its tests.
- **Your own copy of Yuri's Revenge**, to play. Nothing of the game is in
  this repository.

Build the native tests, then the game:

```bash
cmake -S . -B build -G Ninja
ninja -C build
ctest --test-dir build
cmake -S . -B build-win32 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
ninja -C build-win32 app/openyr.exe
```

The full build is large: it takes hours on two cores and up to about
100 GB of disk, mostly for the test programs. While you work, build only what you
need: `ninja -C build tests/<name>_test`, or just `app/openyr.exe`.
That game build is unoptimized, for the debugger. To play or time
your plugin, add `-DOPENYR_OPTIMIZE=ON` to a game tree of its own (the
downloads are built so; see the README).

### The two rules

1. **The original game's path stays as it is.** Every change you make to
   a game function goes inside `if constexpr (Library::Points) { ... }`.
   Inside it, the change runs only when your library is chosen. With
   nothing chosen, the game must do exactly what the original does.
2. **Your plugin's state lives in its own tables.** Never add members to
   the game's classes: their layouts are the original's, and mods,
   saved games and the byte comparison depend on them. Keep your keys in
   maps keyed by the type (see `src/library/delta4terrain.cpp`).

If your plugin reproduces another extension, write it from that
extension's documentation and from how it behaves in the game, never
from its code. `docs/LIBRARIES.md` "Rules" explains why.

### Worked example: Fly harvesters into refineries

This is a real change from the Phobos library (Delta 4), turned into a
library of its own named `Example1` with an INI switch. In the original
game, a harvester with `MovementZone=Fly` shows the "can't go there"
cursor over every building, including your own refinery. With this
plugin and `Example.FlyHarvestersDock=yes` under `[General]`, it shows
the Enter cursor over a refinery that will take it.

The code of every step below compiles. Only the test in step 6 is a
sketch: adapt it from the test file named there.

#### Step 1: find the function

Every game function in `src/` has a comment on the line before it
with its address in the original executable and its name. Search for the
class and function name. The cursor a vehicle shows over an object is
`// gamemd 0x73FD50 UnitClass::MouseOverObject` in
`src/unit/unitmouse.cpp`, and its branch for flying vehicles reads:

```cpp
if (Type->MovementZone == 9) { // +0x5B4; Fly
    action = 0x1F;             // NoEnter
```

`action` is the cursor's action: 3 is Enter, 0x1F is NoEnter.

#### Step 2: name your library

In `src/library/library.h`, add your library to `enum class Id` just
before `Count`:

```cpp
    Delta4, // Phobos 0.4 to 0.4.0.1 (P4)
    Delta5, // Phobos 0.4.0.2 (P5)
    Delta6, // Phobos 0.5 (P6)
    Example1, // docs/PLUGINS.md's worked example
    Count
```

In `src/library/library.cpp`:

- Add `"Example1",` at the end of `Names[]`, in the same place. The
  `static_assert` under it catches a missing name.
- Give it a family of its own in `Family()`, a number no other family
  uses: `case Id::Example1: return 100;`.
- Call your reset in `Clear()`: `Example1::Reset();`.
- Read your keys in `Read_General()`, in its `switch`:
  `case Id::Example1: Example1::Read_General(ini); break;`.
- Include your header: `#include "library/example1.h"`.

Wherever a `switch` over `Library::Id` has no `default`, the compiler
warns that your new name is missing. Give it a case there, or a `break`
where your library has nothing to do.

#### Step 3: write the library

`src/library/example1.h`:

```cpp
#pragma once

// Library Example 1: the worked example of docs/PLUGINS.md. With
// [General] Example.FlyHarvestersDock=yes, a harvester with
// MovementZone=Fly gets the Enter cursor over a refinery that takes it
// (gamemd shows NoEnter over every building for a Fly vehicle).

class CCINIClass;
class ObjectClass;
class UnitClass;

namespace Library {
namespace Example1 {

// Forgets what Read_General read (Library::Clear).
void Reset();

// [General] Example.FlyHarvestersDock= (no).
void Read_General(CCINIClass * ini);

// Whether `unit` may go into `object` with the Enter cursor
// (UnitClass::MouseOverObject).
bool Fly_Docks(UnitClass const * unit, ObjectClass const * object);

} // namespace Example1
} // namespace Library
```

Game headers include library headers, so a library header only
declares classes (`class UnitClass;`) and never includes the game's
headers.

`src/library/example1.cpp`:

```cpp
// Library Example 1 (docs/PLUGINS.md); example1.h.

#include "library/example1.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace Library {
namespace Example1 {

namespace {

bool flyDocks = false; // [General] Example.FlyHarvestersDock=

} // namespace

void Reset()
{
    flyDocks = false;
}

void Read_General(CCINIClass * ini)
{
    if (!Active(Id::Example1) || ini == nullptr) {
        return;
    }
    flyDocks = ini->ReadBool("General", "Example.FlyHarvestersDock", flyDocks);
}

bool Fly_Docks(UnitClass const * unit, ObjectClass const * object)
{
    if (!Active(Id::Example1) || !flyDocks || unit->Type == nullptr || !unit->Type->Harvester
        || object == nullptr || object->WhatAmI() != AbstractType::Building) {
        return false;
    }
    BuildingTypeClass const * const type = static_cast<BuildingClass const *>(object)->Type;
    return type != nullptr && type->Refinery;
}

} // namespace Example1
} // namespace Library
```

New files under `src/` are picked up by the next build (CMake finds
them). Each function asks `Active(Id::Example1)` first, so with your
library not chosen it does nothing.

Keys of a type (a unit, a weapon, a warhead) work the same way through
`Library::Read_Techno_Type`, `Read_Weapon_Type` and the other `Read_*`
calls in `library.h`. Keep them in a map keyed by the type, as
`src/library/delta4terrain.cpp` does with `std::unordered_map`.

#### Step 4: add the extension point

Back in `UnitClass::MouseOverObject`, after the original's line, add
your change inside `Library::Points`, with a `// LIBRARY` comment
saying what it does:

```cpp
if (Type->MovementZone == 9) { // +0x5B4; Fly
    action = 0x1F;
    if constexpr (Library::Points) {
        // LIBRARY Delta4 (Phobos 0.4): a Fly harvester may go into a
        // refinery.
        // LIBRARY Example1: the same, with Example.FlyHarvestersDock=yes.
        if (Library::Delta4::Fly_Docks(this, object) || Library::Example1::Fly_Docks(this, object)) {
            action = 3;
        }
    }
```

and `#include "library/example1.h"` at the top of the file. Where
another library already has a point at the same place, as Delta 4 has
here, add yours to it rather than making a second one.

`Library::Points` is a compile-time switch: building with
`-DOPENYR_LIBRARIES=OFF` removes every extension point, and the byte
comparison with the original executable (`tools/vc6`) always treats it
as off. So your change cannot alter the original's code, only add to it.

#### Step 5: try it in the game

Put this in the game folder's `openyr-libraries.ini`:

```ini
[Libraries]
1=Example1
```

Put this in the mod's `rulesmd.ini`:

```ini
[General]
Example.FlyHarvestersDock=yes
```

Give a harvester `MovementZone=Fly` and point it at your refinery.

#### Step 6: write a test

Tests need no game files. Each `tests/<name>_test.cpp` is its own
program that returns 0 when everything passed, and CMake finds new ones
by their name. Copy the setup from the test of the function you changed;
here that is the "Entering buildings" part of
`tests/w13a_mouseover_test.cpp`. The library half looks like this:

```cpp
Library::Clear();
Library::Select(Library::Id::Example1);
CCINIClass ini;
ini.WriteString("General", "Example.FlyHarvestersDock", "yes");
Library::Read_General(&ini);
CheckIs("Example1: a Fly harvester at a refinery: Enter",
    unit->UnitClass::MouseOverObject(depot, false), 3);
Library::Clear();
CheckIs("no library: NoEnter", unit->UnitClass::MouseOverObject(depot, false), 0x1F);
```

Test both ways: chosen, the new behavior; not chosen, or with the key
off, the original's. Then run it:

```bash
ninja -C build tests/w13a_mouseover_test
build/tests/w13a_mouseover_test
```

#### Step 7: document it

Add a row for each tag or change to `docs/LIBRARIES.md` under your
library's own heading, saying what it does and what tests it. If you
send the change back to this project, that row is how others find it.

## 3. What is hard today

- **No plugin loading.** YR OS cannot load plugin DLLs, and Syringe
  extension DLLs cannot attach to it. A new library means building the
  game again.
- **Combining plugins.** Two people's libraries are combined by merging
  their source, not by dropping two files in a folder.
- **No stable interface.** A library calls the game's functions
  directly. When YR OS changes a function you use, your copy has to take
  that change in.
- **Saved games.** A library's own state (the tables above) is not saved
  in saved games yet. A game saved with a library's feature in use loses
  that state when it is loaded.
- **Windows builds.** Building on Windows itself has never been tried.
  WSL is the likely way.

## Sharing your plugin

YR OS is under the GNU GPL, version 3 or later (`LICENSE`). Anyone may
use, change and share it. If you give someone a game built with your
library, you must also make your source available to them under the
same license, so nobody can lock a version away. The fastest way to
share is a fork of this repository with your library in it.
