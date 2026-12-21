# What YR OS has, and what has been tested

The state of YR OS, written for players and modders. The numbers are from
the release this file came with; `ledger/SUMMARY.md`, `docs/LIBRARIES.md`
and `docs/HUMAN_TESTS.md` hold the exact, current ones.

**In short:** every function of the game's program has been rewritten
and has a test, and whole AI skirmishes play out exactly like the
original's under Wine. It has only ever run under Wine on Linux, never on
real Windows, and most of it has been played by one person. The plugins
for RockPatch, NPatch, Ares and Phobos are built from their documentation
and tested function by function, but none has been checked side by side
with the real extension in a game.

## The game itself

| What | State |
|---|---|
| The program's functions | 19,321 of the 19,963 functions in `gamemd.exe` 1.001 are rewritten as C++, each with a test that pins its behavior against the original's. The other 641 are the Microsoft compiler's runtime library (memory, files, `printf` and the like); YR OS uses its own compiler's instead. That is 98.0% of the program's code bytes, and every function of the game's own code. |
| Same results as the original | Two checks run the original program's code under Wine. `tools/oracle/match` ran 428 functions in both programs on the same inputs: 410 gave the same results, none differed, and 18 could not be run that way. `tools/lockstep.sh` plays a whole skirmish with no player input in both programs from the same random seed: a 30-minute game and another of 13,448 frames ended on the same frame, with every sampled value equal on every frame (money, object counts, the scenario's random numbers). Only the sound timing differs, because it follows the wall clock. |
| Same machine code as the original | Not a goal for playing, but it is how hidden differences are found. Compiled with the original's compiler (Visual C++ 6), 5,655 functions give the original's exact bytes. Most of the rest differ in register choice or layout, which changes nothing a player sees. |
| Tests | About 2,160 test programs. Each builds a small stand-in world (fake houses, units and cells) and calls the real functions. They run as Linux programs and as Windows programs under Wine, and need no game files. See "Test results for this release" below. |
| Played by a person | The owner has played skirmishes on YR OS under Wine with their own mod and found it "pretty good". Campaign missions, long games, network games and other mods have had little or no play. `docs/HUMAN_TESTS.md` is the list of what still needs a person. |
| Windows | **Never run on real Windows.** The Windows download is the same program the Linux one runs under Wine. Reports from Windows are very welcome. |
| Linux | Runs under Wine 9 or newer, with the `play-yros.sh` launcher. There is no native Linux program: the game is a 32-bit Windows program, as the original is. |
| Online play | Not available. CnCNet's client loads DLLs into the game, and YR OS cannot load DLLs. A LAN game between two machines has never been tried. |
| Saved games | Saving and loading work as in the original, which the tests check value by value for one saved scenario. Plugins' own state (shields, attached effects and the like) is not saved yet: a game saved with those features in use loses that state on loading. |
| Fixes | The downloads have no bug fixes: they play like the original, bugs included. The source has optional fixes behind a build switch (`-DOPENYR_FIXES=ON`, listed in `docs/FIXES.md`). The only changes in the downloads make Wine behave like Windows where the original trips over the difference (`src/platform/`). |
| Extension DLLs | Cannot be loaded. Ares, Phobos and other Syringe extensions patch the original program's machine code, which YR OS does not have. The plugins below replace them. |

## Plugins

A plugin (a *library* in the code) adds what a community extension added:
its INI tags and its changes to the game's behavior. Plugins are built
into YR OS and are off until a game folder turns them on
(`docs/PLUGINS.md`). Each one is written from that extension's public
documentation, never from its code. Each change has its own row in
`docs/LIBRARIES.md`.

| Plugin names | Reproduces | Changes built | Still open | Checked in a game |
|---|---|---|---|---|
| `Alpha1` to `Alpha8` | RockPatch 1.00 to 1.10 | 101 (9 more need nothing) | 1 (1.07's fix for a saved-game crash, whose cause the manual does not give) | No |
| `Beta1` to `Beta3` | NPatch 1.00, SE and AE | 22 (7 more need nothing): every change their manuals list | none | No |
| `Beta4`, `Beta5` | NPatch Extended (NPExt) on SE and on AE | 104 (5 of them in part) | 20 not built: most need a failing case seen in a game, which the manual does not give; each row says why | No |
| `Beta6` | NPSE 2.0 | 28 (7 of them in part) | 3 not built (the AimLaser, the Chrono Legionnaire and the Slave Miner changes) | No |
| `Gamma1` to `Gamma12`, `Gamma12A` | Ares 0.1 to 3.0p1, and Antares | 535 (53 more need nothing) | 5 | No |
| `Delta1` to `Delta5` | Phobos 0.1 to 0.4.0.2 | 517 (2 more need nothing) | 34 (mostly bugs the notes name without saying how to make them happen) | No |
| `Delta6` | Phobos 0.5 (unfinished) | 115 | 398: 397 of 0.5's changes not built yet, and 1 open | No |
| Kratos (`Epsilon`) | Kratos | none yet | all; next after Phobos | No |
| `LiveRules` | YR OS's own: change the mod while playing | built: reloads the rules and art files when they are saved or on a key | network games never reload | No |
| `Performance` | YR OS's own, from Udo's Revenge: 21 game speeds, drawing paced apart from the game's ticks | built: the speeds, the clock, the draw cap and the fast fills, in skirmish and campaign; the OpenGL renderer (`Renderer=OpenGL`, full screen) and helper threads; archives kept in memory (`PreloadArchives=`); a glow on laser beams (`LaserGlow=`, OpenGL only); picture and world effects (`Effects=`, `WorldEffects=`, OpenGL only); more units selected and ordered at once (`UnitLimit=`: 500 on screen, 128 orders a frame and 256 carried out a frame raised to 4,096 by default) | network games keep the original's speeds and unit limits; `UnitLimit=` by unit tests only, not in a game; run in a no-input AI skirmish under Wine (over 1,300 ticks a second at speed 21), the sliders not run; the renderer run under Wine with software OpenGL only (movies, menus, a skirmish), not on Windows or a graphics card; the archives read into memory under Wine (690 MB, a skirmish); the glow seen under Wine with test lines only, not on a real beam | No |

What "built" means: the change is in the code, a test checks the
decision it makes (a value read, a target picked, a cursor shown), and
with the plugin off the game is the original. It does not mean the
feature has been seen working in a game: the 383 built rows whose result
only a person can judge (how it looks, sounds or plays) are listed in
`docs/HUMAN_CHECKS_ROWS.md`.

Not included:

- **Kratos** (Kratos Lite and KratosPP): planned after Phobos.
- **Game options plugin** (planned 12-21, to start once Performance and
  Phobos/Kratos are finished): CnCNet-style toggle boxes and drop-down
  menus on the skirmish screen, each able to change `rulesmd.ini`,
  `artmd.ini` and virtually any other INI's entries, with the player
  choosing whether they override the map's entries; the same on the
  campaign screen, changing that campaign without touching other saved
  games. The owner's words (12-21): "Cncnet has really good features for
  customizing skirmish toggleable boxes and drop down menus. I would like
  that as a plug-in for the in game skirmish screen. Make it also usable
  for campaign screen too and actually impact the campaign without
  impacting other saves. Have the skirmish items all support rulesmd.ini
  entries, artmd.ini entries, and virtually any other .ini entries. Allow
  player to define if they override map entries."
- **Map size plugin** (planned 12-21, after the game options plugin):
  maps far past the original's 512-cell stride, toward 10,000 by 10,000,
  as large as the player's memory allows, the size set by the player;
  the height limit's lighting and drawing faults fixed; a map with a list
  of theaters instead of one, each tile and terrain object drawn with its
  own theater's palette. YR OS stays a 32-bit program (the owner's
  choice, 12-21), so its maps are held to what fits in 4 GB: about 1,800
  by 1,800 with the original's cells, roughly 4,500 by 4,500 with a
  compact cell layout (estimates, not measured). A 64-bit build, if one is
  needed, is Udo's Revenge's.
- **Images and lighting plugin** (planned 12-21, after the map size
  plugin): PNG images in place of SHP, and a high-quality animated
  format, so that art no longer needs palettes. Each sprite may have a
  second image, a file of its own, that the modder defines as its
  lighting, giving full colour while the lighting stays under the
  modder's control (the original's SHPs gave up colours for that: certain
  greys meant light at set intensities; the owner, 12-21: the lighting is
  a second image, not shared with the sprite's). Lighting the modder can
  set (the owner's choice, 12-21), each setting in a map's `[Lighting]`
  section with a default in the rules:
  - terrain light levels: the original cuts brightness into 53 levels,
    and into 27 when the light's red, green and blue add up to less than
    2.0 (LightConvertClass::InitLightConvert), so light pools and the
    glow of light posts (AlphaImage=) band; the levels to be the
    modder's, up to 255 (the alpha light table already holds 256);
  - brightness blended across each cell instead of one level per cell;
    drawing in 32-bit colour;
  - the voxel light: the original's sits about 21 degrees below the
    horizon (world direction about 0.201, -0.910, -0.362), so a flat roof
    gets no direct light, only the specular shine units and buildings
    have; projectiles and voxel animations are lit without that shine
    (SetupVoxelSingleLighting), so their tops get none. Its height,
    direction and the diffuse and shine strengths to be the modder's.
    (Phobos's `[AudioVisual] VoxelLightSource=` already moves the
    direction when the Delta 4 library or later is chosen.)
- **YR Dynamic Patcher** mods: they ship C# scripts that patch the
  original program while it runs. YR OS cannot run those. Its own
  `LiveRules` plugin (above) covers the common use, changing a mod's
  rules while playing.
- **The YR aggressive stance DLL**: small, not started.

## How it was tested

- **Unit tests.** About 2,160 test programs, run as Linux programs and as
  Windows programs under Wine. They prove what the code decides. They do
  not prove what the game looks like, sounds like or feels like.
- **Hook sites read, not run.** A plugin change is often a few lines
  inside a large engine function. In 152 test files a comment says that
  call is checked by reading the code, not by running it.
- **Stand-in worlds miss game state.** One change passed all its tests
  and still crashed in a real game. A passing test is not proof that a
  feature works in a game.
- **Whole games.** `tools/launch.sh` starts the real game under Wine;
  `tools/lockstep.sh` compares a no-input skirmish frame by frame with
  the original (above). Neither loads a mod's extension DLL, so no plugin
  has been compared with the real Ares or Phobos.
- **One machine.** Every run so far was under Wine on one Linux machine.

## Test results for this release

<!-- RESULTS -->

Run on 2026-12-20 with `re/verify/night-run.sh`, on commit 61a50a04: the
release's code (the commits after it change only documents and the
release script).

- **Windows build**, the release's own settings (the plugins built in,
  no fixes), run under Wine: all 2,160 test programs passed.
- **Linux build**, with this project's fixes turned on: 2,163 of 2,164
  test programs passed (four of them run only here). The one that failed,
  `w23u_exitwait_test` (leaving a network game over a modem link), reads
  the real clock and fails now and then when the machine is busy: it
  failed the same way in three runs on 12-18, and passed 7 of 8 times
  when run again on its own. It is a fault of the test, not of the game.
- **A whole game against the original**: `tools/lockstep.sh 300 4242`
  played the same no-input skirmish with the release's `openyr.exe` and
  with the original `gamemd.exe` under Wine. Both reached frame 21,225;
  on all 15,699 frames sampled in both, the money, the counts of houses,
  units, buildings, infantry and aircraft and the scenario's random
  numbers were equal. Only the global random generator parted (from
  frame 599, by one draw), as in every earlier comparison. That is put
  down to the things that draw from it on the wall clock, such as sound
  timing; it has not been proven.
- **Not run for this release**: the game on real Windows, a network
  game, any mod's extension DLL, any plugin in a whole game.
