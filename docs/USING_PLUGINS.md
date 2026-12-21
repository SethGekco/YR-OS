# Plugins in YR OS: a guide for players and testers

This guide explains what YR OS's plugins are, where they come from, how
to turn them on and how to tell which ones a mod needs. Each download
has a copy of it named `PLUGINS.txt`. Making a plugin of your own is a
separate guide, `docs/PLUGINS.md`, and needs C++.

## In short

- **You already have every plugin.** They are built into `openyr.exe`.
  There is nothing to download, install or copy for them.
- **They are off until you turn them on.** With none on, YR OS plays as
  the original Yuri's Revenge 1.001.
- **To turn them on**, put a small text file named
  `openyr-libraries.ini` next to `openyr.exe` that lists the ones you
  want, then start the game.
- **Ares.dll, Phobos.dll and Syringe do not work with YR OS.** The
  plugins take their place.

## 1. What a plugin is

Many mods need more than the original game offers: new INI tags, fixed
bugs, new kinds of weapons and superweapons. The community added these
with *extensions*: RockPatch and NPatch (patched game programs), and
Ares and Phobos (DLLs that Syringe loads into `gamemd.exe`).

Those extensions change the original program's machine code, and YR OS
is a different program (the game rebuilt from scratch in C++). So they
cannot load into YR OS. Instead, YR OS has its own copy of what each
extension does, rebuilt from that extension's public documentation.
These copies are YR OS's **plugins**. In the source code and some docs
they are called *libraries*. It is the same thing.

YR OS has two kinds of plugins:

- **Extension plugins** reproduce RockPatch, NPatch, Ares or Phobos, so
  mods made for those extensions can run on YR OS.
- **YR OS's own plugins** add things no extension had: `LiveRules`
  (change a mod while you play) and `Performance` (more game speeds, a
  faster picture, effects and bigger armies). See part 6.

## 2. Where to get plugins

- **They come with YR OS.** Every plugin is inside `openyr.exe`, in both
  the Windows and the Linux download from
  <https://github.com/SethGekco/YR-OS/releases>. A new YR OS version
  brings the plugins' newest work with it. Download the newest version
  to get it.
- **Do not download Ares or Phobos for YR OS.** Their DLLs only work
  with the original `gamemd.exe`. If your mod folder already has
  `Ares.dll`, `Phobos.dll`, `Syringe.exe` and the like, leave them
  there. YR OS ignores them, and your mod still runs on the original
  game as before.
- **Plugins are not separate files.** No folder of plugin files exists
  and none is needed. The only file you make is `openyr-libraries.ini`
  (part 3). The one exception is a picture effect of your own for
  `Performance`, which goes in a `Shaders` folder (part 6).
- **New plugins** are written in C++ and compiled into the game
  (`docs/PLUGINS.md`). One made by someone else comes as their own build
  of `openyr.exe`, not as a file to drop in.

## 3. Turning plugins on

### Step 1: find your game folder

This is your Yuri's Revenge folder: the one with `gamemd.exe`,
`ra2md.mix` and, after you installed YR OS, `openyr.exe` in it.

- **Windows:** the folder you copied `openyr.exe` into.
- **Linux:** the folder you gave `play-yros.sh` the first time. It
  copies `openyr.exe` there.

### Step 2: make the file

In that folder, make a plain text file named exactly
`openyr-libraries.ini`.

- **Windows:** open Notepad, type the lines from step 3, choose
  File, Save As, set "Save as type" to **All files**, and save it as
  `openyr-libraries.ini` in the game folder. Windows hides file
  extensions by default, so a file saved as a text document is really
  `openyr-libraries.ini.txt`, and YR OS will not find it. In File
  Explorer, View, Show, tick **File name extensions** to check.
- **Linux:** any text editor will do.

### Step 3: list the plugins you want

```ini
[Libraries]
1=Gamma12
2=Delta6
```

Each line is a number, `=`, and a plugin's name. The numbers set the
order, starting at 1. This example turns on Ares 3.0 (`Gamma12`) and
Phobos 0.5 (`Delta6`), as a mod using both would need. Part 4 lists
every name.

- Names do not care about upper or lower case.
- A line starting with `;` is a note and does nothing. That is an easy
  way to turn one plugin off for a while: `;2=Delta6`.
- **A misspelled name is skipped without a message.** If a plugin seems
  to do nothing, check its spelling against part 4 first.

### Step 4: start the game

Start YR OS as usual (`openyr.exe` on Windows, `./play-yros.sh` on
Linux). The file is read once, when the game starts. After changing it,
quit the game and start it again.

### Turning plugins off

Delete `openyr-libraries.ini`, rename it (for example to
`openyr-libraries.off`), or put `;` in front of its lines. With no
plugin on, YR OS is the original game.

### The other way: the command line

You can also name plugins when starting the game, one `-LIBRARY=` per
plugin:

- **Windows:** make a shortcut to `openyr.exe`, open its Properties, and
  add to the end of Target:
  `-LIBRARY=Gamma12 -LIBRARY=Delta6`
- **Linux:** `./play-yros.sh -- -LIBRARY=Gamma12 -LIBRARY=Delta6`

The file is read first, then the command line, so the command line adds
to the file and its plugins come later in the order.

## 4. Which plugins a mod needs

### Every plugin

| Name | What it reproduces |
|---|---|
| `Alpha1` | RockPatch 1.00 to 1.04c |
| `Alpha2` | RockPatch 1.05 to 1.05c |
| `Alpha3` | RockPatch 1.06 |
| `Alpha4` | RockPatch 1.07 to 1.07b |
| `Alpha5` | RockPatch 1.08 |
| `Alpha6` | RockPatch 1.08 SE |
| `Alpha7` | RockPatch CE (1.09 and CE74) |
| `Alpha8` | RockPatch 1.10 |
| `Beta1` | NPatch 1.00 |
| `Beta2` | NPatch SE (#0020 to #0022) |
| `Beta3` | NPatch AE (#0011) |
| `Beta4` | NPatch Extended on NPatch SE |
| `Beta5` | NPatch Extended on NPatch AE |
| `Beta6` | NPSE 2.0 |
| `Gamma1` | Ares 0.1 to 0.1p1 |
| `Gamma2` | Ares 0.2 to 0.2p2 |
| `Gamma3` | Ares 0.3 |
| `Gamma4` | Ares 0.4 |
| `Gamma5` | Ares 0.5 |
| `Gamma6` | Ares 0.6 to 0.8 |
| `Gamma7` | Ares 0.9 to 0.B |
| `Gamma8` | Ares 0.C to 0.Cp1 |
| `Gamma9` | Ares 0.D to 0.Dp1 |
| `Gamma10` | Ares 0.E to 1.0p1 |
| `Gamma11` | Ares 2.0 to 2.0p1 |
| `Gamma12` | Ares 3.0 to 3.0p1 |
| `Gamma12A` | Ares 3.0p1 with the fixes of Antares, the rebuilt Ares |
| `Delta1` | Phobos 0.1 to 0.1.1 |
| `Delta2` | Phobos 0.2 to 0.2.2.2 |
| `Delta3` | Phobos 0.3 to 0.3.0.1 |
| `Delta4` | Phobos 0.4 to 0.4.0.1 |
| `Delta5` | Phobos 0.4.0.2 |
| `Delta6` | Phobos 0.5, plus the fixes of its newer development builds made so far (unfinished) |
| `LiveRules` | YR OS's own: change the mod while you play |
| `Performance` | YR OS's own: speeds, picture, effects, bigger armies |

The letter names a *family*: Alpha is RockPatch, Beta NPatch, Gamma
Ares, Delta Phobos. The number is the release, oldest first. Each one
also has every change of the earlier ones of its family that the
extension kept.

### Finding out what your mod uses

- **Look in the mod's folder.** `Ares.dll` means Ares. `Phobos.dll`
  means Phobos. Both together means Ares with Phobos. A launcher named
  `Syringe.exe` or a "run with Syringe" shortcut means one of those two.
  A mod built for RockPatch or NPatch says so in its readme, since
  those were patched game programs, not DLLs.
- **Find the version** in the mod's readme or download page. On
  Windows, right-clicking the DLL and choosing Properties, Details may
  show its version too.
- **Not sure?** Try the newest of the family first: `Gamma12` for Ares,
  `Delta6` for Phobos. If something plays oddly, try the release the
  mod was made with: a few tags changed meaning between releases, which
  is why each release has a name of its own.

### Combining plugins

- **One release per family.** Listing `Gamma11` and then `Gamma12` keeps
  only `Gamma12`.
- **Families combine.** Ares and Phobos together is the common case:
  list the Ares one first, then the Phobos one, as in part 3.
- **When two plugins change the same thing, the one listed later
  wins.**
- `LiveRules` and `Performance` go beside any others.

```ini
[Libraries]
1=Gamma12
2=Delta6
3=Performance
4=LiveRules
```

## 5. How far along the plugins are

Every change each extension documented is a row in `docs/LIBRARIES.md`,
built or not, and `docs/STATUS.md` has the counts. In short:

- The RockPatch, NPatch, Ares and Phobos 0.1 to 0.4 plugins have nearly
  every documented change built. NPatch Extended (`Beta4`, `Beta5`) and
  NPSE 2.0 (`Beta6`) have a few gaps, each listed with its reason.
- `Delta6` (Phobos 0.5 and newer) is about half built. Mods that need
  Phobos 0.5 tags may not play right yet.
- Each change is tested on its own, in a test program. **No plugin has
  been compared side by side with the real extension in a game yet.**
  That is what testers can help with.

### What to report

When a mod plays differently on YR OS than on the original game with its
extension, open an issue at <https://github.com/SethGekco/YR-OS/issues>
with:

- your `openyr-libraries.ini`;
- the mod and the version of Ares or Phobos it ships with;
- what happened, and what happens with the original game.

## 6. YR OS's own plugins

### LiveRules: change a mod while you play

With `LiveRules` on, a skirmish or campaign game reads the mod's rules
again when you save `rulesmd.ini` or `artmd.ini`, so you can change a
value and see it at once. You can also put only the values you are
trying out in a file named `openyr-live.ini` in the game folder:

```ini
[MTNK]
Speed=10
Strength=500
```

A message in the game names what changed. A key can also be set to
reload the rules by hand: Options, Keyboard, Interface, **Reload
rules**. Online games never reload. `docs/PLUGINS.md` has the details.

### Performance: speeds, picture, effects, bigger armies

With `Performance` on, a skirmish or campaign game gets 21 game speeds
on the speed slider instead of 7, draws faster, and can raise the
original's limits on large armies. Its settings go in `RA2MD.INI` in
the game folder, under `[Performance]`:

```ini
[Performance]
SpeedLevel=12         ; 1 to 21 (also on the speed slider)
Renderer=OpenGL       ; the graphics card shows the picture
LaserGlow=40          ; a glow around laser beams, 1 to 100
Effects=Vibrance:40, Sharpen:30, Bloom:25, FXAA:50
WorldEffects=60       ; smoke, dust, sparks, weather, 1 to 100
Weather=Auto          ; None, Auto, Rain, Snow, Hail or Storm
UnitLimit=4096        ; units selected and ordered at once, 500 to 8192
```

A picture effect of your own is a shader file in a `Shaders` folder in
the game folder (`Shaders\<name>.glsl`, named in `Effects=`). The
download's own `Shaders` folder has an example. Each start writes
`openyr-effects.log` in the game folder, saying which effects ran.
Online games keep the original's speeds and limits. The OpenGL renderer
and the effects have only been run under Wine, not yet on Windows or a
real graphics card.

**Telling that it is on:** the speed slider has 21 steps. For the other
plugins, YR OS does not yet show which ones are on: a mod feature that
works is the sign.

## 7. Good to know

- **Saved games:** a plugin's own state is not saved yet. A game saved
  while a plugin's feature was in use loses that feature's state when
  loaded. Load saves with the same plugins on as when they were made.
- **Online play:** CnCNet does not work with YR OS, with or without
  plugins. For any game between players, all of them need the same
  YR OS version, the same plugins and the same mod.
- **Nothing is changed in your game folder** by turning plugins on or
  off. The original `gamemd.exe` still runs your mod with its own
  extensions as before.
